// SPDX-License-Identifier: MIT
// D48 kernel error bounds (D48CWorkOrder.md Phase 3 gate; Swift TestD48Bounds):
// for every resources/d48/transc_truth.txt line (130-digit truth from Python
// decimal), the error of the D48 kernel value in units of its last digit,
// measured with GMP. Each per-function maximum must be at or below the Zig /
// Swift measured maximum on the same vectors, and under the bound the boundary
// test assumes (10^4; pow 10^4 + 1000*10^(sciExp(u)+1)).
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h> // before gmp.h, which then declares gmp_fprintf
#include <stdlib.h>
#include <string.h>

#include <gmp.h>

#include "D128.h"
#include "D128ExpD48.h"
#include "D128LogD48.h"
#include "D128Parse.h"
#include "D48.h"
#include "D48RoundToIntegral.h"

#ifndef D48_RESOURCES_DIR
#define D48_RESOURCES_DIR "."
#endif

static int failures = 0;

// A decimal value sign * c * 10^q.
typedef struct {
    bool neg;
    mpz_t c;
    long q;
} Big;

// Parses "[-]<digits>E<exp>" (modifies nothing; tok is NUL-terminated).
static void parseBig(const char *tok, Big *b) {
    b->neg = tok[0] == '-';
    const char *body = b->neg ? tok + 1 : tok;
    const char *e = strchr(body, 'E');
    if (e == NULL) {
        fprintf(stderr, "bad truth token %s\n", tok);
        exit(2);
    }
    char digits[256];
    size_t n = (size_t)(e - body);
    memcpy(digits, body, n);
    digits[n] = '\0';
    mpz_init_set_str(b->c, digits, 10);
    b->q = strtol(e + 1, NULL, 10);
}

static void mpz_set_u320(mpz_t z, U320 x) {
    int64_t w[5] = {x.dw0, x.dw1, x.dw2, x.dw3, x.dw4};
    mpz_set_ui(z, 0);
    for (int i = 4; i >= 0; i--) {
        mpz_mul_2exp(z, z, 64);
        mpz_add_ui(z, z, (unsigned long)(uint64_t)w[i]);
    }
}

// |R - truth| in units of R's last digit (rounded up), R = coeff * 10^qExp; a
// huge sentinel (2^1000) on a sign mismatch or an absurd exponent spread.
static void unitsOff(mpz_t out, bool neg, U320 coeff, long qExp, const Big *t) {
    if ((neg != t->neg)) {
        mpz_ui_pow_ui(out, 2, 1000);
        return;
    }
    long m = (qExp < t->q) ? qExp : t->q;
    if ((qExp - m > 250) || (t->q - m > 250)) {
        mpz_ui_pow_ui(out, 2, 1000);
        return;
    }
    mpz_t a, b, unit, p;
    mpz_inits(a, b, unit, p, NULL);
    mpz_set_u320(a, coeff);
    mpz_ui_pow_ui(unit, 10, (unsigned long)(qExp - m));
    mpz_mul(a, a, unit);
    mpz_ui_pow_ui(p, 10, (unsigned long)(t->q - m));
    mpz_mul(b, t->c, p);
    mpz_sub(out, a, b);
    mpz_abs(out, out);
    mpz_cdiv_q(out, out, unit);
    mpz_clears(a, b, unit, p, NULL);
}

enum { FN_EXP, FN_EXP10, FN_LN, FN_LOG10, FN_POW, FN_COUNT };
static const char *const FN_NAMES[FN_COUNT] = {"exp", "exp10", "ln", "log10", "pow"};
// Zig prototype / Swift TestD48Bounds: count and maximum error per function.
static const int ZIG_N[FN_COUNT] = {400, 378, 400, 400, 400};
static const long ZIG_MAX[FN_COUNT] = {42, 41, 93, 42, 3764};

static void test_kernelErrorsAtOrBelowZigMaxima(void) {
    const char *path = D48_RESOURCES_DIR "/d48/transc_truth.txt";
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "cannot open %s\n", path);
        failures++;
        return;
    }
    int n[FN_COUNT] = {0};
    mpz_t maxErr[FN_COUNT], err, limit, bound, t;
    for (int i = 0; i < FN_COUNT; i++) { mpz_init(maxErr[i]); }
    mpz_inits(err, limit, bound, t, NULL);
    mpz_set_ui(bound, 10000);
    int over = 0;

    char line[1024];
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if ((line[0] == '#') || (line[0] == '\0')) { continue; }
        char *tok[6];
        int nt = 0;
        for (char *p = strtok(line, " "); (p != NULL) && (nt < 6); p = strtok(NULL, " ")) { tok[nt++] = p; }
        int fn = 0;
        while ((fn < FN_COUNT) && (strcmp(tok[0], FN_NAMES[fn]) != 0)) { fn++; }
        if (fn == FN_COUNT) {
            fprintf(stderr, "unknown fn %s\n", tok[0]);
            failures++;
        return;
        }
        D128 x, y;
        if (!d128_parse(tok[1], &x)) {
            fprintf(stderr, "bad operand %s\n", tok[1]);
            failures++;
        return;
        }
        int arrow = 2;
        if (strcmp(tok[2], "->") != 0) {
            if (!d128_parse(tok[2], &y)) {
                fprintf(stderr, "bad operand %s\n", tok[2]);
                failures++;
        return;
            }
            arrow = 3;
        }
        Big truth;
        parseBig(tok[arrow + 1], &truth);
        D48 x48 = d48_fromD128(x, d128_signFlag(x));

        mpz_set(limit, bound);
        bool skip = false;
        switch (fn) {
        case FN_EXP: {
            if (d128_sciExp(x) >= 6) { skip = true; break; }
            Scaled s = expScaled_d48(x);
            unitsOff(err, false, d48_u320(s.z), (long)d48_qExp(s.z) + s.n, &truth);
            break;
        }
        case FN_EXP10: {
            if (d48_toLongOrMin(x48) != INT64_MIN) { skip = true; break; } // exact integer power
            Scaled s = exp10Scaled_d48(x48);
            unitsOff(err, false, d48_u320(s.z), (long)d48_qExp(s.z) + s.n, &truth);
            break;
        }
        case FN_LN:
        case FN_LOG10: {
            D48 r = d48_logMagnitude(x48, fn == FN_LOG10);
            unitsOff(err, d48_signFlag(r), d48_u320(r), d48_qExp(r), &truth);
            break;
        }
        default: { // FN_POW
            D48 u = d48_multiply(d48_fromD128(y, d128_signFlag(y)), d48_logMagnitude(x48, true));
            if (d48_toLongOrMin(u) != INT64_MIN) { skip = true; break; }
            Scaled s = exp10Scaled_d48(u);
            unitsOff(err, false, d48_u320(s.z), (long)d48_qExp(s.z) + s.n, &truth);
            int e = d48_sciExp(u) + 1;
            mpz_ui_pow_ui(t, 10, (unsigned long)((e > 0) ? e : 0));
            mpz_mul_ui(t, t, 1000);
            mpz_add(limit, bound, t);
            break;
        }
        }
        mpz_clear(truth.c);
        if (skip) { continue; }
        n[fn] += 1;
        if (mpz_cmp(err, maxErr[fn]) > 0) { mpz_set(maxErr[fn], err); }
        if (mpz_cmp(err, limit) > 0) { over += 1; }
    }
    fclose(f);

    for (int fn = 0; fn < FN_COUNT; fn++) {
        gmp_printf("BOUNDS %s: n=%d D48 max %Zd units (Zig/Swift: n=%d max %ld)\n", FN_NAMES[fn], n[fn], maxErr[fn],
                   ZIG_N[fn], ZIG_MAX[fn]);
        if (n[fn] != ZIG_N[fn]) {
            failures++;
            fprintf(stderr, "FAIL %s vector count %d, want %d\n", FN_NAMES[fn], n[fn], ZIG_N[fn]);
        }
        if (mpz_cmp_si(maxErr[fn], ZIG_MAX[fn]) > 0) {
            failures++;
            gmp_fprintf(stderr, "FAIL %s max %Zd above Zig's %ld\n", FN_NAMES[fn], maxErr[fn], ZIG_MAX[fn]);
        }
    }
    if (over != 0) {
        failures++;
        fprintf(stderr, "FAIL %d kernel values outside the boundary-test bound\n", over);
    }
    for (int i = 0; i < FN_COUNT; i++) { mpz_clear(maxErr[i]); }
    mpz_clears(err, limit, bound, t, NULL);
}

int main(void) {
    test_kernelErrorsAtOrBelowZigMaxima();
    if (failures != 0) {
        fprintf(stderr, "test_d48_bounds: %d failures\n", failures);
    } else {
        printf("test_d48_bounds: OK\n");
    }
    return failures != 0;
}

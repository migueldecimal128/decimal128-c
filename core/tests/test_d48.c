// SPDX-License-Identifier: MIT
// The D48 domain (D48CWorkOrder.md Phase 2; Swift TestD48): every D48 operation
// against the Python decimal prec=48 oracle in resources/d48/ops.txt (22,505
// vectors, from decimal128-workorder/d48-prototype/gen_d48_vectors.py), bit for
// bit -- sign, qExp and coefficient; a zero result only has to be zero (the
// domain has no -0 and no zero cohort). Plus the Zig prototype's unit tests, as
// Swift ported them.
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "D48.h"
#include "D48AddSub.h"
#include "D48Compare.h"
#include "D48Div.h"
#include "D48Finalize.h"
#include "D48Fma.h"
#include "D48RoundToIntegral.h"
#include "D48Sqrt.h"
#include "U320.h"
#include "U320DivMG.h"
#include "U320Mul.h"

#ifndef D48_RESOURCES_DIR
#define D48_RESOURCES_DIR "."
#endif

static int failures = 0;

#define CHECK(cond, ...)                                         \
    do {                                                         \
        if (!(cond)) {                                           \
            failures++;                                          \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
            fprintf(stderr, __VA_ARGS__);                        \
            fprintf(stderr, "\n");                               \
        }                                                        \
    } while (0)

// A U320 in decimal (19-digit chunks through the 320÷160 divide). out >= 100.
static void decimal(U320 x, char *out) {
    if (isZero_bool_320(x)) {
        strcpy(out, "0");
        return;
    }
    uint64_t chunks[8];
    int n = 0;
    U192 ten19 = u192_fromDw0((int64_t)10000000000000000000ULL);
    while (!isZero_bool_320(x)) {
        Quot320Rem160 qr = divRem_320_160_mg(x, ten19);
        chunks[n++] = (uint64_t)qr.remDw0;
        x = quot320Rem160_quot(qr);
    }
    int len = sprintf(out, "%" PRIu64, chunks[n - 1]);
    for (int i = n - 2; i >= 0; i--) {
        len += sprintf(out + len, "%019" PRIu64, chunks[i]);
    }
}

// sign + coefficient + "E" + qExp, e.g. "-42E5". out >= 128.
static void show(D48 v, char *out) {
    char digits[100];
    decimal(d48_u320(v), digits);
    sprintf(out, "%s%sE%d", d48_signFlag(v) ? "-" : "", digits, d48_qExp(v));
}

static bool showIs(D48 v, const char *want) {
    char got[128];
    show(v, got);
    if (strcmp(got, want) != 0) {
        fprintf(stderr, "  got %s want %s\n", got, want);
        return false;
    }
    return true;
}

static bool sameD48(D48 got, D48 want) {
    if (d48_isZero(want)) { return d48_isZero(got); }
    return (got.qExpAndSignBit == want.qExpAndSignBit) && (got.coeffDw0 == want.coeffDw0) &&
           (got.coeffDw1 == want.coeffDw1) && (got.coeffDw2 == want.coeffDw2);
}

// Run one `op args -> expected` line (modified in place). Returns 1 if it is a
// vector, 0 for a comment / blank; *ok says whether it passed.
static int runVector(char *line, bool *ok, char *got) {
    if ((line[0] == '\0') || (line[0] == '#')) { return 0; }
    char *tok[8];
    int nt = 0;
    for (char *t = strtok(line, " "); (t != NULL) && (nt < 8); t = strtok(NULL, " ")) { tok[nt++] = t; }
    int arrow = 1;
    while ((arrow < nt) && (strcmp(tok[arrow], "->") != 0)) { arrow++; }
    if ((arrow >= nt - 1) || (arrow > 4)) {
        fprintf(stderr, "bad vector line\n");
        exit(2);
    }
    const char *op = tok[0];
    D48 a[3];
    for (int i = 1; i < arrow; i++) { a[i - 1] = d48_parse(tok[i]); }
    const char *expected = tok[arrow + 1];
    if (strcmp(op, "cmp") == 0) {
        int r = d48_cmpMag(a[0], a[1]);
        *ok = r == atoi(expected);
        sprintf(got, "%d", r);
        return 1;
    }
    if (strcmp(op, "tol") == 0) {
        int64_t r = d48_toLongOrMin(a[0]);
        int64_t want = (strcmp(expected, "MIN") == 0) ? INT64_MIN : strtoll(expected, NULL, 10);
        *ok = r == want;
        sprintf(got, "%" PRId64, r);
        return 1;
    }
    D48 r;
    if (strcmp(op, "add") == 0) { r = d48_add(a[0], a[1]); }
    else if (strcmp(op, "sub") == 0) { r = d48_subtract(a[0], a[1]); }
    else if (strcmp(op, "mul") == 0) { r = d48_multiply(a[0], a[1]); }
    else if (strcmp(op, "sqr") == 0) { r = d48_square(a[0]); }
    else if (strcmp(op, "div") == 0) { r = d48_divide(a[0], a[1]); }
    else if (strcmp(op, "fma") == 0) { r = d48_fma(a[0], a[1], a[2]); }
    else if (strcmp(op, "sqrt") == 0) { r = d48_sqrt(a[0]); }
    else if (strcmp(op, "rta") == 0) { r = d48_roundToIntegralTiesToAway(a[0]); }
    else if (strcmp(op, "rtn") == 0) { r = d48_roundToIntegralTowardNegative(a[0]); }
    else {
        fprintf(stderr, "unknown op %s\n", op);
        exit(2);
    }
    *ok = sameD48(r, d48_parse(expected));
    show(r, got);
    return 1;
}

// Runs the lines of `text`; returns the vector count, adds failures to *nFail and
// prints the first 20.
static int runVectors(const char *text, int *nFail) {
    int total = 0;
    char line[512];
    const char *p = text;
    while (*p != '\0') {
        const char *e = strchr(p, '\n');
        size_t len = (e != NULL) ? (size_t)(e - p) : strlen(p);
        if (len >= sizeof line) {
            fprintf(stderr, "line too long\n");
            exit(2);
        }
        memcpy(line, p, len);
        line[len] = '\0';
        if ((len > 0) && (line[len - 1] == '\r')) { line[len - 1] = '\0'; }
        char copy[512];
        strcpy(copy, line);
        bool ok = true;
        char got[128];
        if (runVector(copy, &ok, got) != 0) {
            total++;
            if (!ok) {
                if (*nFail < 20) { fprintf(stderr, "D48 FAIL: %s  got %s\n", line, got); }
                (*nFail)++;
            }
        }
        p = (e != NULL) ? e + 1 : p + len;
    }
    return total;
}

static char *readFile(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "cannot open %s (run `git submodule update --init`)\n", path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if ((buf == NULL) || (fread(buf, 1, (size_t)n, f) != (size_t)n)) {
        fprintf(stderr, "cannot read %s\n", path);
        exit(2);
    }
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static void test_matchesPythonDecimalPrec48Oracle(void) {
    char *text = readFile(D48_RESOURCES_DIR "/d48/ops.txt");
    int nFail = 0;
    int total = runVectors(text, &nFail);
    free(text);
    CHECK(total == 22505, "vector count %d, want 22505", total);
    CHECK(nFail == 0, "%d of %d D48 vectors failed", nFail, total);
    printf("d48/ops.txt: %d vectors, %d failures\n", total, nFail);
}

// The gate's bite check: a corrupted expected value is reported.
static void test_corruptedExpectedValueIsReported(void) {
    int nGood = 0, nBad = 0;
    runVectors("mul -82004105643687E169 10000000000000E-325 -> -820041056436870000000000000E-156", &nGood);
    fprintf(stderr, "(the next D48 FAIL line is expected: corrupted-vector check)\n");
    runVectors("mul -82004105643687E169 10000000000000E-325 -> -820041056436870000000000001E-156", &nBad);
    CHECK(nGood == 0, "good vector failed");
    CHECK(nBad == 1, "corrupted vector not reported");
}

// MARK: - Zig prototype unit tests (as Swift ported them)

// A D48 from sign, qExp and a decimal coefficient string.
static D48 f(bool sign, int qExp, const char *coeff) {
    char s[160];
    snprintf(s, sizeof s, "%s%sE%d", sign ? "-" : "", coeff, qExp);
    return d48_parse(s);
}

// n copies of ch, then the suffix.
static const char *rep(char ch, int n, const char *suffix) {
    static char buf[4][200];
    static int slot = 0;
    char *b = buf[slot++ & 3];
    memset(b, ch, (size_t)n);
    strcpy(b + n, suffix);
    return b;
}

static void test_packUnpackSignQExpThreeLimbs(void) {
    D48 a = f(true, -1234, rep('9', 48, ""));
    CHECK(d48_qExp(a) == -1234, "qExp");
    CHECK(d48_signFlag(a), "sign");
    CHECK(d48_digitLen(a) == 48, "digitLen");
    CHECK(!d48_signFlag(d48_negated(a)), "negated");
    CHECK(d48_isZero(D48_ZERO), "zero");
}

static void test_multiplyKeepsExactProductsRoundsWideOnes(void) {
    D48 z = d48_multiply(f(false, 2, "6"), f(true, 3, "7")); // 6e2 * -7e3 = -42e5
    CHECK(d48_signFlag(z) && (d48_qExp(z) == 5) && showIs(z, "-42E5"), "6e2 * -7e3");
    // (10^48 - 1)^2 = 10^96 - 2*10^48 + 1 -> rounds to 99..98 (48 digits), qExp 48.
    D48 sq = d48_square(f(false, 0, rep('9', 48, "")));
    CHECK((d48_digitLen(sq) == 48) && (d48_qExp(sq) == 48), "square digits");
    CHECK(showIs(sq, rep('9', 47, "8E48")), "square value");
    CHECK(showIs(d48_fromInt32(-9), "-9E0"), "fromInt32");
}

static void test_finalizeRoundsAndRescales(void) {
    // 49 nines -> 10^48 after rounding -> 10^47 at qExp 2.
    U320 nines49 = sub_320_320x320(mulPow10_320(u320_fromDw0(1), 49), u320_fromDw0(1));
    char want[80];
    snprintf(want, sizeof want, "1%s", rep('0', 47, "E2"));
    CHECK(showIs(d48_finalize_320(false, 0, nines49, RESIDUE_EXACT), want), "49 nines -> 10^47 E2");
    // 10^95 + 5*10^47: drop 48 -> 10^47 (even), exactly half -> keep; with a
    // sticky incoming residue -> round up.
    U320 c = add_320_320x320(mulPow10_320(u320_fromDw0(1), 95), mulPow10_320(u320_fromDw0(5), 47));
    snprintf(want, sizeof want, "1%s", rep('0', 47, "E48"));
    CHECK(showIs(d48_finalize_320(false, 0, c, RESIDUE_EXACT), want), "half, even -> keep");
    snprintf(want, sizeof want, "1%s", rep('0', 46, "1E48"));
    CHECK(showIs(d48_finalize_320(false, 0, c, RESIDUE_LT_HALF), want), "half + sticky -> up");
}

static void test_cmpMagAlignsExponents(void) {
    CHECK(d48_cmpMag(f(false, 2, "5"), f(false, 0, "5")) == 1, "5e2 vs 5");
    CHECK(d48_cmpMag(f(false, 0, "12"), f(false, -1, "120")) == 0, "12 vs 12.0");
    CHECK(d48_cmpMag(f(true, 0, "3"), f(false, 0, "9")) == -1, "-3 vs 9");
    CHECK(d48_cmpMag(f(false, 100000, "1"), f(false, -100000, "7")) == 1, "huge gap");
    CHECK(d48_cmpMag(D48_ZERO, f(false, -100000, "7")) == -1, "zero vs tiny");
    CHECK(d48_cmpMag(D48_ZERO, D48_ZERO) == 0, "zero vs zero");
}

static void test_fmaBasicCancellationAndWorstCaseSum(void) {
    CHECK(showIs(d48_fma(f(false, 0, "3"), f(false, 0, "4"), f(false, 0, "5")), "17E0"), "3*4+5");
    CHECK(d48_isZero(d48_fma(f(false, 0, "3"), f(false, 0, "4"), f(true, 0, "12"))), "3*4-12");
    // x = y = c = 10^48 - 1 at every exponent gap: the like-sign sum stays < 10^96.
    const char *nines = rep('9', 48, "");
    char n48[64];
    strcpy(n48, nines);
    for (int gap = -200; gap <= 200; gap++) {
        D48 r = d48_fma(f(false, 0, n48), f(false, 0, n48), f(false, gap, n48));
        CHECK(d48_digitLen(r) == 48, "fma gap %d", gap);
    }
}

static void test_dividePadsExactQuotientsTo48Digits(void) {
    char want[80];
    snprintf(want, sizeof want, "2%s", rep('0', 47, "E-47"));
    CHECK(showIs(d48_divide(f(false, 0, "6"), f(false, 0, "3")), want), "6/3");
    CHECK(showIs(d48_divide(f(false, 0, "1"), f(false, 0, "3")), rep('3', 48, "E-48")), "1/3");
    snprintf(want, sizeof want, "-%s", rep('6', 47, "7E-48"));
    CHECK(showIs(d48_divide(f(false, 0, "2"), f(true, 0, "3")), want), "2/-3");
}

static void test_squareRoot(void) {
    CHECK(d48_sciExp(d48_sqrt(f(false, 0, "4"))) == 0, "sqrt 4");
    CHECK(d48_isZero(d48_sqrt(D48_ZERO)), "sqrt 0");
    CHECK(showIs(d48_sqrt(f(false, 0, "2")), "141421356237309504880168872420969807856967187538E-47"), "sqrt 2");
}

static void test_roundToIntegralAndToLong(void) {
    CHECK(showIs(d48_roundToIntegralTiesToAway(f(false, -1, "25")), "3E0"), "rta 2.5");
    CHECK(showIs(d48_roundToIntegralTiesToAway(f(true, -1, "25")), "-3E0"), "rta -2.5");
    CHECK(showIs(d48_roundToIntegralTowardNegative(f(false, -1, "27")), "2E0"), "rtn 2.7");
    CHECK(showIs(d48_roundToIntegralTowardNegative(f(true, -1, "21")), "-3E0"), "rtn -2.1");
    CHECK(d48_isZero(d48_roundToIntegralTiesToAway(f(false, -200, "7"))), "rta tiny");
    CHECK(showIs(d48_roundToIntegralTowardNegative(f(true, -200, "7")), "-1E0"), "rtn -tiny");
    CHECK(d48_toLongOrMin(D48_ZERO) == 0, "tol 0");
    CHECK(d48_toLongOrMin(f(false, 2, "5")) == 500, "tol 500");
    CHECK(d48_toLongOrMin(f(true, 0, "42")) == -42, "tol -42");
    CHECK(d48_toLongOrMin(f(false, -1, "25")) == INT64_MIN, "tol 2.5");
    CHECK(d48_toLongOrMin(f(false, -2, "100")) == 1, "tol 1.00");
    CHECK(d48_toLongOrMin(f(true, 0, "9223372036854775808")) == INT64_MIN, "tol -2^63"); // -2^63 itself
}

int main(void) {
    test_matchesPythonDecimalPrec48Oracle();
    test_corruptedExpectedValueIsReported();
    test_packUnpackSignQExpThreeLimbs();
    test_multiplyKeepsExactProductsRoundsWideOnes();
    test_finalizeRoundsAndRescales();
    test_cmpMagAlignsExponents();
    test_fmaBasicCancellationAndWorstCaseSum();
    test_dividePadsExactQuotientsTo48Digits();
    test_squareRoot();
    test_roundToIntegralAndToLong();
    if (failures != 0) {
        fprintf(stderr, "test_d48: %d failures\n", failures);
    } else {
        printf("test_d48: OK\n");
    }
    return failures != 0;
}

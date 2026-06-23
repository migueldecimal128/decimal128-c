// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>

#include <gmp.h>

#include "CalcBitLenDigitLen.h"
#include "DivPow10.h"

// Phase D: div_256_pow10_q256res against a GMP oracle. This drives the 256-bit
// Barrett chunk kernels (32-bit and 54-bit variants across the 64/118/172/226/
// 256-bit length bands) that finalize_256 -> multiply depends on -- the highest
// transcription risk in the phase, so it gets a real big-integer oracle.
static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

static void mpz_set_u256(mpz_t z, int64_t d0, int64_t d1, int64_t d2, int64_t d3) {
    mpz_t t;
    mpz_init(t);
    mpz_set_ui(z, (uint64_t)d3);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (uint64_t)d2);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (uint64_t)d1);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (uint64_t)d0);
    mpz_add(z, z, t);
    mpz_clear(t);
}

static void mpz_get_u256(mpz_t v, int64_t *out4) {
    mpz_t t;
    mpz_init_set(t, v);
    for (int i = 0; i < 4; i++) {
        out4[i] = (int64_t)mpz_get_ui(t);
        mpz_fdiv_q_2exp(t, t, 64);
    }
    mpz_clear(t);
}

static int expectedResidue(mpz_t rem, mpz_t divisor) {
    if (mpz_sgn(rem) == 0) { return 0; }
    mpz_t twice;
    mpz_init(twice);
    mpz_mul_2exp(twice, rem, 1);
    int c = mpz_cmp(twice, divisor);
    mpz_clear(twice);
    return (c < 0) ? 1 : (c == 0) ? 2 : 3;
}

static uint64_t rng = 0xDEADBEEFCAFEF00DULL;
static uint64_t nextRand(void) {
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return rng;
}

int main(void) {
    mpz_t ten, pow10_76, x, p10, expQuot, expRem, gotQuot;
    mpz_inits(ten, pow10_76, x, p10, expQuot, expRem, gotQuot, NULL);
    mpz_set_ui(ten, 10);
    mpz_pow_ui(pow10_76, ten, 76);

    int band32 = 0, band54 = 0; // count tests reaching each pow5-kernel family
    for (int it = 0; it < 80000; it++) {
        // Vary magnitude: randomly keep 1..4 limbs so the 64/128/192/256-bit
        // length bands (and both 32-bit and 54-bit kernels) are all exercised.
        int limbs = 1 + (int)(nextRand() % 4);
        int64_t d[4] = {0, 0, 0, 0};
        for (int i = 0; i < limbs; i++) { d[i] = (int64_t)nextRand(); }

        mpz_set_u256(x, d[0], d[1], d[2], d[3]);
        mpz_mod(x, x, pow10_76); // keep digitLen <= 76
        if (mpz_sgn(x) == 0) { continue; }

        int64_t xl[4];
        mpz_get_u256(x, xl);
        U256 xv = {.dw0 = xl[0], .dw1 = xl[1], .dw2 = xl[2], .dw3 = xl[3]};

        int pow10 = 1 + (int)(nextRand() % 76); // 1..76
        if (pow10 <= 4) { band54++; } else { band32++; }

        Quot256Residue q = div_256_pow10_q256res(xv, pow10);

        mpz_pow_ui(p10, ten, (unsigned long)pow10);
        mpz_fdiv_qr(expQuot, expRem, x, p10);
        int er = expectedResidue(expRem, p10);

        mpz_set_u256(gotQuot, q.quotDw0, q.quotDw1, q.quotDw2, q.quotDw3);
        if (mpz_cmp(gotQuot, expQuot) != 0 || q.residue != er) {
            char xs[96], qs[96], es[96];
            gmp_snprintf(xs, sizeof xs, "%Zd", x);
            gmp_snprintf(qs, sizeof qs, "%Zd", gotQuot);
            gmp_snprintf(es, sizeof es, "%Zd", expQuot);
            CHECK(0, "x=%s /10^%d: quot got %s exp %s; residue got %d exp %d",
                  xs, pow10, qs, es, q.residue, er);
            if (failures > 20) { break; }
        }

        // Cross-check the q128res path where it is in contract: x is at most 38
        // digits (so the underlying div_128_pow10 recipmul range holds) and
        // pow10 < digitLen(x) (quotient non-zero, fits 128 bits).
        int dl256 = digitLen_int_256(xl[0], xl[1], xl[2], xl[3]);
        if (dl256 <= 38 && pow10 < dl256) {
            Quot128Residue q128 = div_256_pow10_q128res(xv, pow10);
            CHECK(q128.quotDw0 == q.quotDw0 && q128.quotDw1 == q.quotDw1
                      && q128.residue == q.residue,
                  "q128res disagrees with q256res for pow10=%d", pow10);
        }
    }

    CHECK(band32 > 0 && band54 > 0, "exercised both 32-bit and 54-bit kernel families");

    mpz_clears(ten, pow10_76, x, p10, expQuot, expRem, gotQuot, NULL);

    if (failures == 0) {
        printf("core_div256: all checks passed (32-bit band=%d, 54-bit band=%d)\n", band32, band54);
        return 0;
    }
    fprintf(stderr, "core_div256: %d failure(s)\n", failures);
    return 1;
}

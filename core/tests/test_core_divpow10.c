// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <gmp.h>

#include "CalcBitLenDigitLen.h" // digitLen_int_128 (GMP-tested) for picking pow10
#include "DivPow10.h"

// Phase C: div_128_pow10_q128res against a GMP oracle. This is the divider at
// the heart of Finalize, dispatching across the magic / Barrett / direct /
// RRMP10 strategies by pow10 -- the highest transcription risk in the phase, so
// it gets a real big-integer oracle (the corpus arrives later in R0).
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

static void mpz_set_u128(mpz_t z, int64_t dw0, int64_t dw1) {
    mpz_t lo;
    mpz_init(lo);
    mpz_set_ui(z, (uint64_t)dw1);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(lo, (uint64_t)dw0);
    mpz_add(z, z, lo);
    mpz_clear(lo);
}

static void mpz_get_u128(mpz_t v, int64_t *dw0, int64_t *dw1) {
    mpz_t t;
    mpz_init_set(t, v);
    *dw0 = (int64_t)mpz_get_ui(t);
    mpz_fdiv_q_2exp(t, t, 64);
    *dw1 = (int64_t)mpz_get_ui(t);
    mpz_clear(t);
}

// Expected residue of rem against divisor (divisor even): 0 EXACT, else compare
// 2*rem to divisor -> 1 LT_HALF, 2 HALF, 3 GT_HALF.
static int expectedResidue(mpz_t rem, mpz_t divisor) {
    if (mpz_sgn(rem) == 0) { return 0; }
    mpz_t twice;
    mpz_init(twice);
    mpz_mul_2exp(twice, rem, 1);
    int c = mpz_cmp(twice, divisor);
    mpz_clear(twice);
    return (c < 0) ? 1 : (c == 0) ? 2 : 3;
}

static uint64_t rng = 0x123456789ABCDEFULL;
static uint64_t nextRand(void) {
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return rng;
}

int main(void) {
    mpz_t x, ten, p10, halfDivisor, expQuot, expRem, gotQuot;
    mpz_inits(x, ten, p10, halfDivisor, expQuot, expRem, gotQuot, NULL);
    mpz_set_ui(ten, 10);

    mpz_t pow10_38;
    mpz_init(pow10_38);
    mpz_pow_ui(pow10_38, ten, 38); // keep x < 10^38 so digitLen <= 38

    int iterations = 60000;
    int tested[40] = {0}; // count of tests per pow10 value, to confirm coverage
    for (int it = 0; it < iterations; it++) {
        int64_t dw0 = (int64_t)nextRand();
        int64_t dw1 = (int64_t)(nextRand() & 0x3FFFFFFFFFFFFFFFULL); // keep < 2^126

        mpz_set_u128(x, dw0, dw1);
        mpz_mod(x, x, pow10_38); // x in [0, 10^38)
        if (mpz_sgn(x) == 0) { continue; }

        // Re-split the (reduced) x back into limbs and use the code's own
        // (GMP-tested) digit length to pick a valid pow10 -- mpz_sizeinbase
        // base 10 can be 1 too large, which would violate pow10 < digitLen.
        int64_t xdw0, xdw1;
        mpz_get_u128(x, &xdw0, &xdw1);
        U128 xv = {.dw0 = xdw0, .dw1 = xdw1};
        int digitLen = digitLen_int_128(xdw0, xdw1);
        if (digitLen < 2) { continue; }

        // Pick pow10 in [1, digitLen-1], cycling to cover all strategy bands.
        int pow10 = 1 + (int)(nextRand() % (uint64_t)(digitLen - 1));
        if (pow10 < 1 || pow10 >= digitLen) { continue; }

        Quot128Residue q = div_128_pow10_q128res(xv, pow10);

        mpz_pow_ui(p10, ten, (unsigned long)pow10);
        mpz_fdiv_qr(expQuot, expRem, x, p10);
        mpz_fdiv_q_2exp(halfDivisor, p10, 1);
        int er = expectedResidue(expRem, p10);

        mpz_set_u128(gotQuot, q.quotDw0, q.quotDw1);
        if (mpz_cmp(gotQuot, expQuot) != 0 || q.residue != er) {
            char xs[64], qs[64], es[64];
            gmp_snprintf(xs, sizeof xs, "%Zd", x);
            gmp_snprintf(qs, sizeof qs, "%Zd", gotQuot);
            gmp_snprintf(es, sizeof es, "%Zd", expQuot);
            CHECK(0, "x=%s /10^%d: quot got %s exp %s, residue got %d exp %d",
                  xs, pow10, qs, es, q.residue, er);
            if (failures > 20) { break; }
        }
        if (pow10 < 40) { tested[pow10]++; }
    }

    // Confirm we exercised the 128-bit divPow10 dispatch across its range:
    // magic (pow10==1) and the recipmul kernel (low 2..13, mid 14..19, high
    // 20..37 -- one uniform kernel since D45, no longer separate strategy bands).
    CHECK(tested[1] > 0, "covered magic (pow10==1)");
    int recipLow = 0, recipMid = 0, recipHigh = 0;
    for (int p = 2; p <= 13; p++) { recipLow += tested[p]; }
    for (int p = 14; p <= 19; p++) { recipMid += tested[p]; }
    for (int p = 20; p <= 37; p++) { recipHigh += tested[p]; }
    CHECK(recipLow > 0, "covered recipmul low band");
    CHECK(recipMid > 0, "covered recipmul mid band");
    CHECK(recipHigh > 0, "covered recipmul high band");

    mpz_clears(x, ten, p10, halfDivisor, expQuot, expRem, gotQuot, pow10_38, NULL);

    if (failures == 0) {
        printf("core_divpow10: all checks passed (recipmul low/mid/high=%d/%d/%d)\n",
               recipLow, recipMid, recipHigh);
        return 0;
    }
    fprintf(stderr, "core_divpow10: %d failure(s)\n", failures);
    return 1;
}

// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>

#include <gmp.h>

#include "U256Div.h"

// Phase D: the Knuth Algorithm D divider (DivKnuth via U256Div) against a GMP
// oracle. Exercises the n=2/3/4 divisor-limb paths over random 256-bit
// dividends, checking q*y + r == x and 0 <= r < y -- the highest transcription
// risk for division.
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

static void mpz_set_un(mpz_t z, const int64_t *limbs, int n) {
    mpz_t t;
    mpz_init(t);
    mpz_set_ui(z, 0);
    for (int i = n - 1; i >= 0; i--) {
        mpz_mul_2exp(z, z, 64);
        mpz_set_ui(t, (uint64_t)limbs[i]);
        mpz_add(z, z, t);
    }
    mpz_clear(t);
}

static uint64_t rng = 0x51ED270B1A2B3C4DULL;
static uint64_t nextRand(void) {
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return rng;
}

// Random value with `limbs` 64-bit words (the rest zero); never all-zero.
static void randLimbs(int64_t *out, int limbs) {
    for (int i = 0; i < 4; i++) { out[i] = 0; }
    int nonzero = 0;
    for (int i = 0; i < limbs; i++) {
        out[i] = (int64_t)nextRand();
        if (out[i] != 0) { nonzero = 1; }
    }
    if (!nonzero) { out[0] = 1; }
}

int main(void) {
    mpz_t mx, my, mq, mr, mcheck, mqgot, mrgot;
    mpz_inits(mx, my, mq, mr, mcheck, mqgot, mrgot, NULL);

    int n2 = 0, n3 = 0, n4 = 0;
    for (int it = 0; it < 120000; it++) {
        int64_t x[4];
        randLimbs(x, 1 + (int)(nextRand() % 4));

        // --- u256DivRem128: 128-bit divisor (1 or 2 limbs). ---
        int64_t y[4];
        randLimbs(y, 1 + (int)(nextRand() % 2));
        U128 y128 = {.dw0 = y[0], .dw1 = y[1]};
        if (y[1] != 0) {
            n4++;
        } else {
            n2++;
        }
        U256 xv = {.dw0 = x[0], .dw1 = x[1], .dw2 = x[2], .dw3 = x[3]};
        Quot256Rem128 qr = u256DivRem128(xv, y128);

        mpz_set_un(mx, x, 4);
        mpz_set_un(my, y, 2);
        mpz_fdiv_qr(mq, mr, mx, my);
        int64_t qlimbs[4] = {qr.quotDw0, qr.quotDw1, qr.quotDw2, qr.quotDw3};
        int64_t rlimbs[2] = {qr.remDw0, qr.remDw1};
        mpz_set_un(mqgot, qlimbs, 4);
        mpz_set_un(mrgot, rlimbs, 2);
        if (mpz_cmp(mqgot, mq) != 0 || mpz_cmp(mrgot, mr) != 0) {
            CHECK(0, "u256DivRem128 mismatch at it=%d", it);
            if (failures > 10) { break; }
        }

        // --- u256DivRem256: 256-bit divisor (1..4 limbs); exercises n=3 too. ---
        int64_t y2[4];
        randLimbs(y2, 1 + (int)(nextRand() % 4));
        if (y2[3] == 0 && y2[2] != 0) { n3++; }
        U256 y2v = {.dw0 = y2[0], .dw1 = y2[1], .dw2 = y2[2], .dw3 = y2[3]};
        Quot256Rem256 qr2 = u256DivRem256(xv, y2v);

        mpz_set_un(my, y2, 4);
        mpz_fdiv_qr(mq, mr, mx, my);
        int64_t q2limbs[4] = {qr2.quotDw0, qr2.quotDw1, qr2.quotDw2, qr2.quotDw3};
        int64_t r2limbs[4] = {qr2.remDw0, qr2.remDw1, qr2.remDw2, qr2.remDw3};
        mpz_set_un(mqgot, q2limbs, 4);
        mpz_set_un(mrgot, r2limbs, 4);
        if (mpz_cmp(mqgot, mq) != 0 || mpz_cmp(mrgot, mr) != 0) {
            CHECK(0, "u256DivRem256 mismatch at it=%d", it);
            if (failures > 10) { break; }
        }
    }

    CHECK(n2 > 0 && n3 > 0 && n4 > 0, "exercised n=2/3/4 divisor paths (%d/%d/%d)", n2, n3, n4);

    mpz_clears(mx, my, mq, mr, mcheck, mqgot, mrgot, NULL);

    if (failures == 0) {
        printf("core_knuth: all checks passed (n2=%d n3=%d n4=%d)\n", n2, n3, n4);
        return 0;
    }
    fprintf(stderr, "core_knuth: %d failure(s)\n", failures);
    return 1;
}

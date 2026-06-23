// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>

#include <gmp.h>

#include "U256Div.h"
#include "U256DivMG.h"  // div_256_128_q128r128_mg (the <=128-bit-quotient hot path)

// The Möller–Granlund reciprocal divider (U256DivMG via U256Div) against a GMP
// oracle. Exercises the 128-bit-divisor paths (n=2 and n=4 limbs) over random
// 256-bit dividends, checking q*y + r == x and 0 <= r < y -- the highest
// transcription risk for division.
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

    int n2 = 0, n4 = 0;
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

    }

    CHECK(n2 > 0 && n4 > 0, "exercised n=2/4 divisor paths (%d/%d)", n2, n4);

    // --- div_256_128_q128r128_mg: the <=128-bit-quotient divide hot path. ---
    // Construct in-contract inputs x = q*y + r with q < 2^128 (so the quotient
    // fits 128 bits), y > 2^64, r < y, x > 2^128; then check the divider recovers
    // (q, r). This 2-step wrapper is reached only via the D128 divide contract,
    // not via the general u256DivRem128 above.
    int n2step = 0;
    for (int it = 0; it < 80000; it++) {
        int64_t ql[4];
        randLimbs(ql, 1 + (int)(nextRand() % 2));  // q: 1..2 limbs (<= 128 bits)
        int64_t yl[2] = {(int64_t)nextRand(), (int64_t)(nextRand() | 1)};  // y.dw1 != 0

        mpz_set_un(mq, ql, 2);
        mpz_set_un(my, yl, 2);
        int64_t rl[2] = {(int64_t)nextRand(), (int64_t)nextRand()};
        mpz_set_un(mr, rl, 2);
        mpz_mod(mr, mr, my);  // r in [0, y)

        mpz_mul(mx, mq, my);
        mpz_add(mx, mx, mr);  // x = q*y + r
        if (mpz_sizeinbase(mx, 2) > 256) { continue; }  // x must fit 256 bits
        if (mpz_sizeinbase(mx, 2) <= 128) { continue; } // contract: x > 2^128

        int64_t xl[4];
        mpz_set(mcheck, mx);
        for (int i = 0; i < 4; i++) {
            xl[i] = (int64_t)mpz_get_ui(mcheck);  // least-significant 64 bits
            mpz_fdiv_q_2exp(mcheck, mcheck, 64);
        }

        U256 xv = {.dw0 = xl[0], .dw1 = xl[1], .dw2 = xl[2], .dw3 = xl[3]};
        U128 y128 = {.dw0 = yl[0], .dw1 = yl[1]};
        Quot128Rem128 qr = div_256_128_q128r128_mg(xv, y128);
        int64_t gotq[4] = {qr.quotDw0, qr.quotDw1, 0, 0};
        int64_t gotr[2] = {qr.remDw0, qr.remDw1};
        mpz_set_un(mqgot, gotq, 4);
        mpz_set_un(mrgot, gotr, 2);
        if (mpz_cmp(mqgot, mq) != 0 || mpz_cmp(mrgot, mr) != 0) {
            CHECK(0, "div_256_128_q128r128_mg mismatch at it=%d", it);
            if (failures > 10) { break; }
        }
        n2step++;
    }

    CHECK(n2step > 10000, "exercised the 2-step hot path (%d)", n2step);

    mpz_clears(mx, my, mq, mr, mcheck, mqgot, mrgot, NULL);

    if (failures == 0) {
        printf("core_mg: all checks passed (n2=%d n4=%d n2step=%d)\n", n2, n4, n2step);
        return 0;
    }
    fprintf(stderr, "core_mg: %d failure(s)\n", failures);
    return 1;
}

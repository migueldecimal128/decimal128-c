// SPDX-License-Identifier: MIT
//
// Validates divPow10_q128res_256_recipmul (single reciprocal-multiply kernel
// for x / 10^pow10, 256-bit dividend / coefficient > 128 bits -> 128-bit
// quotient, pow10 1..77) against the GMP big-integer oracle: explicit limb
// extremes, per-k boundary vectors hitting the EXACT/HALF/GT transitions
// exactly (the worst case for reciprocal exactness), and a deterministic random
// sweep over all k. The oracle is the definition of the result, so any
// disagreement is a kernel (or M/S table) defect. The 256-path constraint is
// q = x/10^k < 2^128 with x < 2^256.
#include "test_util.h"

#include "DivPow10RecipMul256.h"

static int failures = 0;

// SplitMix64: deterministic, reproducible across runs and platforms.
static uint64_t sm_state;
static uint64_t sm_next(void) {
    sm_state += 0x9E3779B97F4A7C15ULL;
    uint64_t z = sm_state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// A uniform-ish random mpz in [0, bound): 256 random bits reduced mod bound.
static void rand_below(mpz_t out, const mpz_t bound) {
    if (mpz_sgn(bound) <= 0) {
        mpz_set_ui(out, 0);
        return;
    }
    int64_t w[4] = {(int64_t)sm_next(), (int64_t)sm_next(), (int64_t)sm_next(), (int64_t)sm_next()};
    mpz_set_u256v(out, w[0], w[1], w[2], w[3]);
    mpz_mod(out, out, bound);
}

// Check one (x, k) against the oracle. `x` must be < 2^256 with x/10^k < 2^128.
static void check_val(mpz_t X, int k) {
    mpz_t P, EQ, ER, GQ;
    mpz_inits(P, EQ, ER, GQ, NULL);
    mpz_ui_pow_ui(P, 10, (unsigned long)k);
    mpz_fdiv_qr(EQ, ER, X, P);

    int64_t L[4];
    mpz_get_limbs(X, L, 4);
    Quot128Residue g = divPow10_q128res_256_recipmul(L[0], L[1], L[2], L[3], k);
    mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
    char xs[90];
    gmp_snprintf(xs, sizeof xs, "%Zd", X);
    CHECK(mpz_cmp(EQ, GQ) == 0, "quot x=%s k=%d", xs, k);
    CHECK(g.residue == expected_residue(ER, P), "residue x=%s k=%d", xs, k);

    mpz_clears(P, EQ, ER, GQ, NULL);
}

int main(void) {
    mpz_t TWO256, TWO128, P, half, maxQ, xHiK, m, base, off, val, q, r, tmp;
    mpz_inits(TWO256, TWO128, P, half, maxQ, xHiK, m, base, off, val, q, r, tmp, NULL);
    mpz_set_ui(TWO256, 1);
    mpz_mul_2exp(TWO256, TWO256, 256);
    mpz_set_ui(TWO128, 1);
    mpz_mul_2exp(TWO128, TWO128, 128);

    // --- boundary vectors: m*10^k + {0,1,half-1,half,half+1,10^k-1} ---
    // m in {0,1,2,3, maxQ/2, maxQ-1, maxQ}; maxQ = min(2^128-1, (2^256-1)/10^k)
    // is the largest quotient keeping x < 2^256 and < 2^128, so the top-of-range
    // cases land exactly on the residue transitions.
    for (int k = 1; k <= 77; k++) {
        mpz_ui_pow_ui(P, 10, (unsigned long)k);
        mpz_fdiv_q_2exp(half, P, 1);  // 10^k / 2 (exact: 10^k even)
        // maxQ = min(2^128 - 1, (2^256 - 1) / 10^k)
        mpz_sub_ui(maxQ, TWO256, 1);
        mpz_fdiv_q(maxQ, maxQ, P);
        mpz_sub_ui(tmp, TWO128, 1);
        if (mpz_cmp(maxQ, tmp) > 0) {
            mpz_set(maxQ, tmp);
        }

        for (int mi = 0; mi < 7; mi++) {
            switch (mi) {
                case 0: mpz_set_ui(m, 0); break;
                case 1: mpz_set_ui(m, 1); break;
                case 2: mpz_set_ui(m, 2); break;
                case 3: mpz_set_ui(m, 3); break;
                case 4: mpz_fdiv_q_2exp(m, maxQ, 1); break;  // maxQ/2
                case 5: mpz_sub_ui(m, maxQ, 1); break;       // maxQ-1
                default: mpz_set(m, maxQ); break;            // maxQ
            }
            if (mpz_sgn(m) < 0 || mpz_cmp(m, maxQ) > 0) {
                continue;
            }
            mpz_mul(base, m, P);
            for (int oi = 0; oi < 6; oi++) {
                switch (oi) {
                    case 0: mpz_set_ui(off, 0); break;        // EXACT
                    case 1: mpz_set_ui(off, 1); break;        // LT (low)
                    case 2: mpz_sub_ui(off, half, 1); break;  // LT (near half)
                    case 3: mpz_set(off, half); break;        // HALF
                    case 4: mpz_add_ui(off, half, 1); break;  // GT (near half)
                    default: mpz_sub_ui(off, P, 1); break;    // GT (high)
                }
                mpz_add(val, base, off);
                if (mpz_cmp(val, TWO256) >= 0) {
                    continue;  // keep x < 2^256
                }
                check_val(val, k);
            }
        }
    }

    // --- deterministic random sweep, all k ---
    sm_state = 0x0F1E2D3C4B5A6987ULL;
    const int perK = 1500;
    for (int k = 1; k <= 77; k++) {
        mpz_ui_pow_ui(P, 10, (unsigned long)k);
        // maxQ as above; xHiK = min(2^256 - 1, 10^k * 2^128 - 1)
        mpz_sub_ui(maxQ, TWO256, 1);
        mpz_fdiv_q(maxQ, maxQ, P);
        mpz_sub_ui(tmp, TWO128, 1);
        if (mpz_cmp(maxQ, tmp) > 0) {
            mpz_set(maxQ, tmp);
        }
        mpz_mul(xHiK, P, TWO128);
        mpz_sub_ui(xHiK, xHiK, 1);
        mpz_sub_ui(tmp, TWO256, 1);
        if (mpz_cmp(xHiK, tmp) > 0) {
            mpz_set(xHiK, tmp);
        }
        mpz_t maxQexcl, xHiKincl;
        mpz_inits(maxQexcl, xHiKincl, NULL);
        mpz_add_ui(maxQexcl, maxQ, 1);
        mpz_add_ui(xHiKincl, xHiK, 1);
        for (int i = 0; i < perK; i++) {
            // (a) q*10^k + r: hits every residue, q < 2^128 by construction.
            rand_below(q, maxQexcl);
            rand_below(r, P);
            mpz_mul(val, q, P);
            mpz_add(val, val, r);
            if (mpz_cmp(val, TWO256) < 0) {
                check_val(val, k);
            }
            // (b) a uniform full-range x (exercises hi != 0, the 256-path).
            rand_below(val, xHiKincl);
            check_val(val, k);
        }
        mpz_clears(maxQexcl, xHiKincl, NULL);
    }

    mpz_clears(TWO256, TWO128, P, half, maxQ, xHiK, m, base, off, val, q, r, tmp, NULL);

    if (failures == 0) {
        printf("test_divpow10_recipmul256: OK\n");
    }
    return failures != 0;
}

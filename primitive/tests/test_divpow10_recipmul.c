// SPDX-License-Identifier: MIT
//
// Validates divPow10_q128res_128_recipmul (single reciprocal-multiply kernel
// for x / 10^pow10, pow10 1..38) against the GMP big-integer oracle: explicit
// limb extremes, per-k boundary vectors around each residue transition, and a
// deterministic random sweep. The oracle is the definition of the result, so
// any disagreement is a kernel (or M/S table) defect. The random sweep and the
// top-of-range boundary vectors are the real exercise of the table -- large
// dividends are the worst case for reciprocal exactness.
#include "test_util.h"

#include "DivPow10RecipMul128.h"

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

// Check one (x, k) against the oracle.
static void check_dw(int64_t dw0, int64_t dw1, int k) {
    mpz_t X, P, EQ, ER, GQ;
    mpz_inits(X, P, EQ, ER, GQ, NULL);
    mpz_set_u128v(X, dw0, dw1);
    mpz_ui_pow_ui(P, 10, (unsigned long)k);
    mpz_fdiv_qr(EQ, ER, X, P);

    Quot128Residue g = divPow10_q128res_128_recipmul(dw0, dw1, k);
    mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
    CHECK(mpz_cmp(EQ, GQ) == 0, "quot dw0=%016llx dw1=%016llx k=%d",
          (unsigned long long)dw0, (unsigned long long)dw1, k);
    CHECK(g.residue == expected_residue(ER, P), "residue dw0=%016llx dw1=%016llx k=%d",
          (unsigned long long)dw0, (unsigned long long)dw1, k);

    mpz_clears(X, P, EQ, ER, GQ, NULL);
}

// Check an mpz value known to be < 2^128.
static void check_val(mpz_t val, int k) {
    int64_t out[2];
    mpz_get_limbs(val, out, 2);
    check_dw(out[0], out[1], k);
}

int main(void) {
    // --- explicit limb extremes, all k ---
    const int64_t limbs[] = {0, 1, -1, (int64_t)0x8000000000000000ULL,
                             0x0123456789ABCDEFLL, (int64_t)0xDEADBEEFCAFEBABEULL};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));
    for (int k = 1; k <= 38; k++)
        for (int i = 0; i < nl; i++)
            for (int j = 0; j < nl; j++)
                check_dw(limbs[i], limbs[j], k);

    // --- boundary vectors: m*10^k + {0,1,half-1,half,half+1,10^k-1} ---
    // m in {0,1,2,3, maxM/2, maxM-1, maxM}, where maxM is the largest m with
    // m*10^k + (10^k-1) <= 2^128-1, so the top-of-range cases land exactly on
    // the EXACT/HALF residue transitions.
    {
        mpz_t U128MAX, P, half, maxM, m, base, off, val, tmp;
        mpz_inits(U128MAX, P, half, maxM, m, base, off, val, tmp, NULL);
        mpz_set_ui(U128MAX, 1);
        mpz_mul_2exp(U128MAX, U128MAX, 128);
        mpz_sub_ui(U128MAX, U128MAX, 1);
        for (int k = 1; k <= 38; k++) {
            mpz_ui_pow_ui(P, 10, (unsigned long)k);
            mpz_fdiv_q_2exp(half, P, 1);          // 10^k / 2 (exact: 10^k even)
            mpz_sub(maxM, U128MAX, P);            // maxM = (2^128-1 - (10^k-1)) / 10^k
            mpz_add_ui(maxM, maxM, 1);
            mpz_fdiv_q(maxM, maxM, P);

            for (int mi = 0; mi < 7; mi++) {
                switch (mi) {
                    case 0: mpz_set_ui(m, 0); break;
                    case 1: mpz_set_ui(m, 1); break;
                    case 2: mpz_set_ui(m, 2); break;
                    case 3: mpz_set_ui(m, 3); break;
                    case 4: mpz_fdiv_q_2exp(m, maxM, 1); break;          // maxM/2
                    case 5: mpz_sub_ui(m, maxM, 1); break;              // maxM-1
                    default: mpz_set(m, maxM); break;                   // maxM
                }
                if (mpz_sgn(m) < 0) continue;  // maxM-1 with maxM==0 (cannot happen for k<=38)
                mpz_mul(base, m, P);           // base + (10^k-1) <= 2^128-1 by maxM
                for (int oi = 0; oi < 6; oi++) {
                    switch (oi) {
                        case 0: mpz_set_ui(off, 0); break;             // EXACT
                        case 1: mpz_set_ui(off, 1); break;             // LT (low)
                        case 2: mpz_sub_ui(off, half, 1); break;       // LT (near half)
                        case 3: mpz_set(off, half); break;             // HALF
                        case 4: mpz_add_ui(off, half, 1); break;       // GT (near half)
                        default: mpz_sub_ui(off, P, 1); break;         // GT (high)
                    }
                    mpz_add(val, base, off);
                    check_val(val, k);
                }
            }
        }
        mpz_clears(U128MAX, P, half, maxM, m, base, off, val, tmp, NULL);
    }

    // --- deterministic random sweep, all k ---
    sm_state = 0x1234567890ABCDEFULL;
    const int perK = 2000;
    for (int k = 1; k <= 38; k++) {
        for (int i = 0; i < perK; i++) {
            // Vary magnitude: mask to a random bit length so small dividends
            // are covered alongside full-width ones.
            int bits = (int)(sm_next() % 128) + 1;  // 1..128
            uint64_t lo = sm_next();
            uint64_t hi = sm_next();
            if (bits < 64) {
                hi = 0;
                lo &= (bits == 0) ? 0 : ((1ULL << bits) - 1);
            } else if (bits < 128) {
                hi &= (1ULL << (bits - 64)) - 1;
            }
            check_dw((int64_t)lo, (int64_t)hi, k);
        }
    }

    if (failures == 0) {
        printf("test_divpow10_recipmul: OK\n");
    }
    return failures != 0;
}

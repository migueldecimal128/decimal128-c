// SPDX-License-Identifier: MIT
//
// Validates divPow10_q128res_192_recipmul (the 3x3 narrowed kernel for
// x / 10^pow10 when A = x>>(pow10-1) < 2^191, pow10 1..77 -> 128-bit quotient)
// against TWO oracles: the GMP big-integer definition, and -- PRIMARY per the
// work order -- the 4x4 divPow10_q128res_256_recipmul, whose result the 3x3 must
// reproduce bit-for-bit. Explicit boundary vectors land the top of range with A
// just below 2^191 (the worst case for a 192-bit reciprocal) exactly on the
// EXACT/HALF/GT transitions; a deterministic random sweep covers all k. Domain:
// x < 2^256, x/10^k < 2^128 (q128res), AND A = x>>(k-1) < 2^191 (the 3x3 gate).
#include "test_util.h"

#include "DivPow10RecipMul192.h"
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

static void rand_below(mpz_t out, const mpz_t bound) {
    if (mpz_sgn(bound) <= 0) {
        mpz_set_ui(out, 0);
        return;
    }
    int64_t w[4] = {(int64_t)sm_next(), (int64_t)sm_next(), (int64_t)sm_next(), (int64_t)sm_next()};
    mpz_set_u256v(out, w[0], w[1], w[2], w[3]);
    mpz_mod(out, out, bound);
}

// A = X >> (k-1) < 2^191 ?
static int a_fits_191(mpz_t X, int k) {
    mpz_t A, two191;
    mpz_inits(A, two191, NULL);
    mpz_fdiv_q_2exp(A, X, (mp_bitcnt_t)(k - 1));
    mpz_set_ui(two191, 1);
    mpz_mul_2exp(two191, two191, 191);
    int fits = mpz_cmp(A, two191) < 0;
    mpz_clears(A, two191, NULL);
    return fits;
}

// Check one (x, k). `x` must satisfy the 3x3 domain (caller guarantees).
static void check_val(mpz_t X, int k) {
    mpz_t P, EQ, ER, GQ;
    mpz_inits(P, EQ, ER, GQ, NULL);
    mpz_ui_pow_ui(P, 10, (unsigned long)k);
    mpz_fdiv_qr(EQ, ER, X, P);

    int64_t L[4];
    mpz_get_limbs(X, L, 4);
    Quot128Residue g = divPow10_q128res_192_recipmul(L[0], L[1], L[2], L[3], k);
    mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
    char xs[90];
    gmp_snprintf(xs, sizeof xs, "%Zd", X);
    // (1) GMP big-integer oracle
    CHECK(mpz_cmp(EQ, GQ) == 0, "quot x=%s k=%d", xs, k);
    CHECK(g.residue == expected_residue(ER, P), "residue x=%s k=%d", xs, k);
    // (2) PRIMARY: bit-identical to the 4x4 256-kernel
    Quot128Residue g256 = divPow10_q128res_256_recipmul(L[0], L[1], L[2], L[3], k);
    CHECK(g.quotDw0 == g256.quotDw0 && g.quotDw1 == g256.quotDw1 && g.residue == g256.residue,
          "3x3 != 4x4 x=%s k=%d", xs, k);

    mpz_clears(P, EQ, ER, GQ, NULL);
}

// xCap = largest x in the 3x3 domain: min(2^256-1, 10^k*2^128-1, 2^(190+k)-1).
static void x_cap(mpz_t xCap, mpz_t P, int k, const mpz_t TWO256, const mpz_t TWO128) {
    mpz_t t;
    mpz_init(t);
    mpz_sub_ui(xCap, TWO256, 1);         // 2^256 - 1
    mpz_mul(t, P, TWO128);
    mpz_sub_ui(t, t, 1);                 // 10^k * 2^128 - 1
    if (mpz_cmp(t, xCap) < 0) {
        mpz_set(xCap, t);
    }
    mpz_set_ui(t, 1);
    mpz_mul_2exp(t, t, (mp_bitcnt_t)(190 + k));
    mpz_sub_ui(t, t, 1);                 // 2^(190+k) - 1  (A < 2^191)
    if (mpz_cmp(t, xCap) < 0) {
        mpz_set(xCap, t);
    }
    mpz_clear(t);
}

int main(void) {
    mpz_t TWO256, TWO128, P, half, maxQ, xCap, m, base, off, val, q, r;
    mpz_inits(TWO256, TWO128, P, half, maxQ, xCap, m, base, off, val, q, r, NULL);
    mpz_set_ui(TWO256, 1);
    mpz_mul_2exp(TWO256, TWO256, 256);
    mpz_set_ui(TWO128, 1);
    mpz_mul_2exp(TWO128, TWO128, 128);

    // --- boundary vectors: m*10^k + {0,1,half-1,half,half+1,10^k-1} ---
    for (int k = 1; k <= 77; k++) {
        mpz_ui_pow_ui(P, 10, (unsigned long)k);
        mpz_fdiv_q_2exp(half, P, 1);  // 10^k / 2
        x_cap(xCap, P, k, TWO256, TWO128);
        mpz_fdiv_q(maxQ, xCap, P);    // maxQ = xCap / 10^k (already <= 2^128-1)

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
                    case 0: mpz_set_ui(off, 0); break;
                    case 1: mpz_set_ui(off, 1); break;
                    case 2: mpz_sub_ui(off, half, 1); break;
                    case 3: mpz_set(off, half); break;
                    case 4: mpz_add_ui(off, half, 1); break;
                    default: mpz_sub_ui(off, P, 1); break;
                }
                mpz_add(val, base, off);
                if (mpz_cmp(val, xCap) > 0 || !a_fits_191(val, k)) {
                    continue;
                }
                check_val(val, k);
            }
        }
    }

    // --- deterministic random sweep, all k ---
    sm_state = 0x0192019201920192ULL;
    const int perK = 1500;
    for (int k = 1; k <= 77; k++) {
        mpz_ui_pow_ui(P, 10, (unsigned long)k);
        x_cap(xCap, P, k, TWO256, TWO128);
        mpz_fdiv_q(maxQ, xCap, P);
        mpz_t maxQexcl, xCapIncl;
        mpz_inits(maxQexcl, xCapIncl, NULL);
        mpz_add_ui(maxQexcl, maxQ, 1);
        mpz_add_ui(xCapIncl, xCap, 1);
        for (int i = 0; i < perK; i++) {
            // (a) q*10^k + r: hits every residue, respects all bounds.
            rand_below(q, maxQexcl);
            rand_below(r, P);
            mpz_mul(val, q, P);
            mpz_add(val, val, r);
            if (mpz_cmp(val, xCap) <= 0 && a_fits_191(val, k)) {
                check_val(val, k);
            }
            // (b) a uniform x in [0, xCap] (A near 2^191 for large k).
            rand_below(val, xCapIncl);
            if (a_fits_191(val, k)) {
                check_val(val, k);
            }
        }
        mpz_clears(maxQexcl, xCapIncl, NULL);
    }

    mpz_clears(TWO256, TWO128, P, half, maxQ, xCap, m, base, off, val, q, r, NULL);

    if (failures == 0) {
        printf("test_divpow10_recipmul192: OK\n");
    }
    return failures != 0;
}

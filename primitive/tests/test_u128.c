// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "u128.h"

static int failures = 0;

static void mpz_of_U128(mpz_t z, U128 v) { mpz_set_u128v(z, v.dw0, v.dw1); }

int main(void) {
    const int64_t limbs[] = {
        0, 1, 2,
        (int64_t)0x8000000000000000ULL, (int64_t)0xFFFFFFFFFFFFFFFFULL,
        0x7FFFFFFFFFFFFFFFLL, 0x0123456789ABCDEFLL, (int64_t)0xDEADBEEFCAFEBABEULL};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));

    // samples: U128{lo, hi} over all limb pairs.
    U128 samples[64];
    int ns = 0;
    for (int hi = 0; hi < nl; hi++) {
        for (int lo = 0; lo < nl; lo++) {
            samples[ns].dw0 = limbs[lo];
            samples[ns].dw1 = limbs[hi];
            ns++;
        }
    }

    mpz_t X, Y, E, G, MASK;
    mpz_inits(X, Y, E, G, MASK, NULL);
    mpz_set_ui(MASK, 1);
    mpz_mul_2exp(MASK, MASK, 128);
    mpz_sub_ui(MASK, MASK, 1); // 2^128 - 1

    for (int i = 0; i < ns; i++) {
        U128 x = samples[i];
        mpz_set_u128v(X, x.dw0, x.dw1);

        for (int j = 0; j < ns; j++) {
            U128 y = samples[j];
            mpz_set_u128v(Y, y.dw0, y.dw1);

            mpz_add(E, X, Y); mpz_fdiv_r_2exp(E, E, 128);
            mpz_of_U128(G, add_128_128x128(x.dw0, x.dw1, y.dw0, y.dw1));
            CHECK(mpz_cmp(E, G) == 0, "add");

            mpz_sub(E, X, Y); mpz_fdiv_r_2exp(E, E, 128);
            mpz_of_U128(G, sub_128_128x128(x.dw0, x.dw1, y.dw0, y.dw1));
            CHECK(mpz_cmp(E, G) == 0, "sub");

            mpz_mul(E, X, Y); mpz_fdiv_r_2exp(E, E, 128);
            mpz_of_U128(G, mul_128_128x128(x.dw0, x.dw1, y.dw0, y.dw1));
            CHECK(mpz_cmp(E, G) == 0, "mul");

            mpz_and(E, X, Y);
            mpz_of_U128(G, and_128_128x128(x.dw0, x.dw1, y.dw0, y.dw1));
            CHECK(mpz_cmp(E, G) == 0, "and");

            mpz_ior(E, X, Y);
            mpz_of_U128(G, or_128_128x128(x.dw0, x.dw1, y.dw0, y.dw1));
            CHECK(mpz_cmp(E, G) == 0, "or");

            mpz_xor(E, X, Y);
            mpz_of_U128(G, xor_128_128x128(x.dw0, x.dw1, y.dw0, y.dw1));
            CHECK(mpz_cmp(E, G) == 0, "xor");

            int ec = mpz_cmp(X, Y);
            ec = (ec < 0) ? -1 : (ec > 0) ? 1 : 0;
            CHECK(cmp_int_128x128(x.dw0, x.dw1, y.dw0, y.dw1) == ec, "cmp");

            Diff128Swap d = subAbs_d128swap_128x128(x.dw0, x.dw1, y.dw0, y.dw1);
            mpz_sub(E, X, Y); mpz_abs(E, E);
            mpz_set_u128v(G, d.diffDw0, d.diffDw1);
            CHECK(mpz_cmp(E, G) == 0, "subAbs diff");
            CHECK(d.swap == (mpz_cmp(Y, X) > 0), "subAbs swap");
        }

        // not
        mpz_xor(E, MASK, X);
        mpz_of_U128(G, not_128_128(x.dw0, x.dw1));
        CHECK(mpz_cmp(E, G) == 0, "not");

        // shifts
        const int counts[] = {0, 1, 7, 63, 64, 65, 100, 127};
        for (int k = 0; k < (int)(sizeof(counts) / sizeof(counts[0])); k++) {
            int n = counts[k];
            mpz_mul_2exp(E, X, n); mpz_fdiv_r_2exp(E, E, 128);
            mpz_of_U128(G, shl_128_128(x.dw0, x.dw1, n));
            CHECK(mpz_cmp(E, G) == 0, "shl %d", n);

            mpz_fdiv_q_2exp(E, X, n);
            mpz_of_U128(G, shr_128_128(x.dw0, x.dw1, n));
            CHECK(mpz_cmp(E, G) == 0, "shr %d", n);
        }
    }

    // mul_128_64x64 (exact full-width)
    for (int i = 0; i < nl; i++) {
        for (int j = 0; j < nl; j++) {
            mpz_set_u64v(X, limbs[i]);
            mpz_set_u64v(Y, limbs[j]);
            mpz_mul(E, X, Y);
            mpz_of_U128(G, mul_128_64x64(limbs[i], limbs[j]));
            CHECK(mpz_cmp(E, G) == 0, "mul_128_64x64");
        }
    }

    mpz_clears(X, Y, E, G, MASK, NULL);

    if (failures == 0) {
        printf("u128: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "u128: %d failure(s)\n", failures);
    return 1;
}

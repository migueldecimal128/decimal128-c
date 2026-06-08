// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "mulpow10.h"

static int failures = 0;

static void mpz_of_U128(mpz_t z, U128 v) { mpz_set_u128v(z, v.dw0, v.dw1); }
static void mpz_of_U256(mpz_t z, U256 v) { mpz_set_u256v(z, v.dw0, v.dw1, v.dw2, v.dw3); }

int main(void) {
    const int64_t M = -1;
    const int64_t limbs[] = {
        0, 1, M, (int64_t)0x8000000000000000ULL,
        0x0123456789ABCDEFLL, (int64_t)0xDEADBEEFCAFEBABEULL};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));

    mpz_t X, P, E, G, MOD128, MOD256;
    mpz_inits(X, P, E, G, MOD128, MOD256, NULL);
    mpz_set_ui(MOD128, 1);
    mpz_mul_2exp(MOD128, MOD128, 128);
    mpz_set_ui(MOD256, 1);
    mpz_mul_2exp(MOD256, MOD256, 256);

    // mulPow10_128_128: low 128 bits of x * 10^pow10 (wrapping).
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int p = 0; p <= 38; p++) {
                mpz_set_u128v(X, limbs[i], limbs[j]);
                mpz_ui_pow_ui(P, 10, (unsigned long)p);
                mpz_mul(E, X, P);
                mpz_fdiv_r_2exp(E, E, 128); // wrap mod 2^128
                mpz_of_U128(G, mulPow10_128_128(limbs[i], limbs[j], p));
                CHECK(mpz_cmp(E, G) == 0, "mulPow10_128_128 x=(%d,%d) p=%d", i, j, p);
            }

    // mulPow10_256_128: x is 128-bit, result 256-bit; verify in range, skip overflow.
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int p = 0; p <= 77; p++) {
                mpz_set_u128v(X, limbs[i], limbs[j]);
                mpz_ui_pow_ui(P, 10, (unsigned long)p);
                mpz_mul(E, X, P);
                if (mpz_cmp(E, MOD256) < 0) {
                    mpz_of_U256(G, mulPow10_256_128(limbs[i], limbs[j], p));
                    CHECK(mpz_cmp(E, G) == 0, "mulPow10_256_128 x=(%d,%d) p=%d", i, j, p);
                }
            }

    // mulPow10_256_256: x is 256-bit, result 256-bit; verify in range, skip overflow.
    // Inputs span hi==0 (exercises the 128-wide sub-paths) and hi!=0.
    {
        U256 xs[] = {
            {1, 0, 0, 0},
            {M, 0, 0, 0},
            {M, M, 0, 0},
            {0x0123456789ABCDEFLL, 0, 0, 0},
            {M, M, M, 0},
            {M, M, M, M},
            {7, 11, 0, 0},
            {M, 3, 0, 0}};
        int nx = (int)(sizeof(xs) / sizeof(xs[0]));
        for (int xi = 0; xi < nx; xi++)
            for (int p = 0; p <= 77; p++) {
                mpz_set_u256v(X, xs[xi].dw0, xs[xi].dw1, xs[xi].dw2, xs[xi].dw3);
                mpz_ui_pow_ui(P, 10, (unsigned long)p);
                mpz_mul(E, X, P);
                if (mpz_cmp(E, MOD256) < 0) {
                    mpz_of_U256(G, mulPow10_256_256(xs[xi].dw0, xs[xi].dw1, xs[xi].dw2,
                                                    xs[xi].dw3, p));
                    CHECK(mpz_cmp(E, G) == 0, "mulPow10_256_256 x=%d p=%d", xi, p);
                }
            }
    }

    mpz_clears(X, P, E, G, MOD128, MOD256, NULL);
    if (failures == 0) {
        printf("mulpow10: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "mulpow10: %d failure(s)\n", failures);
    return 1;
}

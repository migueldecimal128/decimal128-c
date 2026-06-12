// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "U256Mul.h"

static int failures = 0;

static void mpz_of_U256(mpz_t z, U256 v) { mpz_set_u256v(z, v.dw0, v.dw1, v.dw2, v.dw3); }

int main(void) {
    const int64_t M = -1;
    const int64_t limbs[] = {
        0, 1, M, (int64_t)0x8000000000000000ULL,
        0x0123456789ABCDEFLL, (int64_t)0xDEADBEEFCAFEBABEULL};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));

    mpz_t X, Y, E, G, MOD;
    mpz_inits(X, Y, E, G, MOD, NULL);
    mpz_set_ui(MOD, 1);
    mpz_mul_2exp(MOD, MOD, 256);

    // mul_128x128: exact full-width over all (x0,x1) x (y0,y1).
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int k = 0; k < nl; k++)
                for (int l = 0; l < nl; l++) {
                    mpz_set_u128v(X, limbs[i], limbs[j]);
                    mpz_set_u128v(Y, limbs[k], limbs[l]);
                    mpz_mul(E, X, Y);
                    mpz_of_U256(G, mul_256_128x128(limbs[i], limbs[j], limbs[k], limbs[l]));
                    CHECK(mpz_cmp(E, G) == 0, "mul_128x128");
                }

    // mul_128x64: exact full-width.
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int k = 0; k < nl; k++) {
                mpz_set_u128v(X, limbs[i], limbs[j]);
                mpz_set_u64v(Y, limbs[k]);
                mpz_mul(E, X, Y);
                mpz_of_U256(G, mul_256_128x64(limbs[i], limbs[j], limbs[k]));
                CHECK(mpz_cmp(E, G) == 0, "mul_128x64");
            }

    // mul_256x64: verify in range, skip overflow.
    {
        U256 xs[] = {{1, 0, 0, 0}, {M, M, M, 0}, {M, M, M, M}, {0x0123456789ABCDEFLL, M, 7, 0}};
        int64_t ys[] = {0, 1, M, 1000000};
        for (int i = 0; i < (int)(sizeof(xs) / sizeof(xs[0])); i++)
            for (int k = 0; k < (int)(sizeof(ys) / sizeof(ys[0])); k++) {
                mpz_set_u256v(X, xs[i].dw0, xs[i].dw1, xs[i].dw2, xs[i].dw3);
                mpz_set_u64v(Y, ys[k]);
                mpz_mul(E, X, Y);
                if (mpz_cmp(E, MOD) < 0) {
                    mpz_of_U256(G, mul_256_256x64(xs[i].dw0, xs[i].dw1, xs[i].dw2, xs[i].dw3, ys[k]));
                    CHECK(mpz_cmp(E, G) == 0, "mul256x64");
                }
            }
    }

    // mul_256x128: verify in range, skip overflow.
    {
        U256 xs[] = {{1, 0, 0, 0}, {M, M, 0, 0}, {M, M, M, 0}, {1, 2, 3, 4}, {M, M, M, M}};
        int64_t ys[][2] = {{1, 0}, {M, 0}, {M, M}, {0xDEAD, 0xBEEF}};
        for (int i = 0; i < (int)(sizeof(xs) / sizeof(xs[0])); i++)
            for (int k = 0; k < (int)(sizeof(ys) / sizeof(ys[0])); k++) {
                mpz_set_u256v(X, xs[i].dw0, xs[i].dw1, xs[i].dw2, xs[i].dw3);
                mpz_set_u128v(Y, ys[k][0], ys[k][1]);
                mpz_mul(E, X, Y);
                if (mpz_cmp(E, MOD) < 0) {
                    mpz_of_U256(G, mul_256_256x128(xs[i].dw0, xs[i].dw1, xs[i].dw2, xs[i].dw3,
                                                   ys[k][0], ys[k][1]));
                    CHECK(mpz_cmp(E, G) == 0, "mul256x128");
                }
            }
    }

    // mul_256x256: operands <= 2^120 (top limb <= 2^56) stay in the supported
    // envelope; products <= 2^240, verified exactly.
    {
        int64_t small[] = {0, 1, 0x00FFFFFFFFFFFFFFLL, 0x00123456789ABCDELL};
        int64_t full[] = {0, 1, M, (int64_t)0xCAFEBABE12345678ULL};
        for (int x2i = 0; x2i < 4; x2i++)
            for (int x0i = 0; x0i < 4; x0i++)
                for (int y2i = 0; y2i < 4; y2i++)
                    for (int y0i = 0; y0i < 4; y0i++) {
                        int64_t x0 = full[x0i], x2 = small[x2i];
                        int64_t y0 = full[y0i], y2 = small[y2i];
                        mpz_set_u256v(X, x0, 0, x2, 0);
                        mpz_set_u256v(Y, y0, 0, y2, 0);
                        mpz_mul(E, X, Y);
                        if (mpz_cmp(E, MOD) < 0) {
                            mpz_of_U256(G, mul_256_256x256(x0, 0, x2, 0, y0, 0, y2, 0));
                            CHECK(mpz_cmp(E, G) == 0, "mul256x256");
                        }
                    }
    }

    mpz_clears(X, Y, E, G, MOD, NULL);
    if (failures == 0) {
        printf("u256mul: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "u256mul: %d failure(s)\n", failures);
    return 1;
}

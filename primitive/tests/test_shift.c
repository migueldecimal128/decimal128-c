// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "u256shift.h"

static int failures = 0;

static void mpz_of_U256(mpz_t z, U256 v) { mpz_set_u256v(z, v.dw0, v.dw1, v.dw2, v.dw3); }

int main(void) {
    const int64_t M = -1;
    const int64_t limbs[] = {0, 1, M, (int64_t)0x8000000000000000ULL,
                             0x0123456789ABCDEFLL, (int64_t)0xDEADBEEFCAFEBABEULL};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));

    mpz_t X, E, G, MOD;
    mpz_inits(X, E, G, MOD, NULL);
    mpz_set_ui(MOD, 1);
    mpz_mul_2exp(MOD, MOD, 256);

    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int k = 0; k < nl; k++)
                for (int l = 0; l < nl; l++) {
                    int64_t x0 = limbs[i], x1 = limbs[j], x2 = limbs[k], x3 = limbs[l];
                    mpz_set_u256v(X, x0, x1, x2, x3);

                    // shl1: (x << 1) mod 2^256
                    mpz_mul_2exp(E, X, 1);
                    mpz_mod(E, E, MOD);
                    mpz_of_U256(G, shl1_256_256(x0, x1, x2, x3));
                    CHECK(mpz_cmp(E, G) == 0, "shl1 (%d,%d,%d,%d)", i, j, k, l);

                    // shr1: x >> 1
                    mpz_fdiv_q_2exp(E, X, 1);
                    mpz_of_U256(G, shr1_256_256(x0, x1, x2, x3));
                    CHECK(mpz_cmp(E, G) == 0, "shr1 (%d,%d,%d,%d)", i, j, k, l);

                    // shr_n for a spread of shift counts
                    int ns[] = {0, 1, 31, 63, 64, 65, 127, 128, 129, 200, 255};
                    for (int t = 0; t < (int)(sizeof(ns) / sizeof(ns[0])); t++) {
                        int n = ns[t];
                        mpz_fdiv_q_2exp(E, X, n);
                        mpz_of_U256(G, shr_256_256(x0, x1, x2, x3, n));
                        CHECK(mpz_cmp(E, G) == 0, "shr_%d (%d,%d,%d,%d)", n, i, j, k, l);
                    }
                }

    mpz_clears(X, E, G, MOD, NULL);
    if (failures == 0) {
        printf("shift: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "shift: %d failure(s)\n", failures);
    return 1;
}

// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "U256AddSub.h"

static int failures = 0;

static void mpz_of_U256(mpz_t z, U256 v) { mpz_set_u256v(z, v.dw0, v.dw1, v.dw2, v.dw3); }

int main(void) {
    const int64_t M = -1; // 2^64 - 1
    const int64_t B = (int64_t)0x8000000000000000ULL;

    U256 s[] = {
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {M, 0, 0, 0},
        {M, M, 0, 0},
        {M, M, M, 0},
        {M, M, M, M},
        {0x0123456789ABCDEFLL, (int64_t)0x89ABCDEF01234567ULL, (int64_t)0xDEADBEEFCAFEBABEULL, 1},
        {B, B, B, B},
    };
    const int ns = (int)(sizeof(s) / sizeof(s[0]));
    const int64_t y64s[] = {0, 1, M, B};

    mpz_t X, Y, E, G, MOD;
    mpz_inits(X, Y, E, G, MOD, NULL);
    mpz_set_ui(MOD, 1);
    mpz_mul_2exp(MOD, MOD, 256); // 2^256

    for (int i = 0; i < ns; i++) {
        mpz_set_u256v(X, s[i].dw0, s[i].dw1, s[i].dw2, s[i].dw3);

        for (int j = 0; j < ns; j++) {
            mpz_set_u256v(Y, s[j].dw0, s[j].dw1, s[j].dw2, s[j].dw3);

            // add 256x256: verify in range, skip overflow (would abort).
            mpz_add(E, X, Y);
            if (mpz_cmp(E, MOD) < 0) {
                mpz_of_U256(G, add_256_256x256(s[i].dw0, s[i].dw1, s[i].dw2, s[i].dw3,
                                               s[j].dw0, s[j].dw1, s[j].dw2, s[j].dw3));
                CHECK(mpz_cmp(E, G) == 0, "add256x256");
            }

            // add 256x128 (y low half).
            {
                mpz_t Y128;
                mpz_init(Y128);
                mpz_set_u128v(Y128, s[j].dw0, s[j].dw1);
                mpz_add(E, X, Y128);
                if (mpz_cmp(E, MOD) < 0) {
                    mpz_of_U256(G, add_256_256x128(s[i].dw0, s[i].dw1, s[i].dw2, s[i].dw3,
                                                   s[j].dw0, s[j].dw1));
                    CHECK(mpz_cmp(E, G) == 0, "add256x128");
                }
                mpz_clear(Y128);
            }

            // add 128x128 (x,y both low halves) -- never overflows.
            {
                mpz_t X128, Y128;
                mpz_init(X128);
                mpz_init(Y128);
                mpz_set_u128v(X128, s[i].dw0, s[i].dw1);
                mpz_set_u128v(Y128, s[j].dw0, s[j].dw1);
                mpz_add(E, X128, Y128);
                mpz_of_U256(G, add_256_128x128(s[i].dw0, s[i].dw1, s[j].dw0, s[j].dw1));
                CHECK(mpz_cmp(E, G) == 0, "add128x128");
                mpz_clears(X128, Y128, NULL);
            }

            // sub 256x256: verify when X >= Y, skip underflow.
            if (mpz_cmp(X, Y) >= 0) {
                mpz_sub(E, X, Y);
                mpz_of_U256(G, sub_256_256x256(s[i].dw0, s[i].dw1, s[i].dw2, s[i].dw3,
                                               s[j].dw0, s[j].dw1, s[j].dw2, s[j].dw3));
                CHECK(mpz_cmp(E, G) == 0, "sub256x256");
            }

            // subAbs 256x256.
            Diff256Swap d = subAbs_d256swap_256x256(s[i].dw0, s[i].dw1, s[i].dw2, s[i].dw3,
                                                    s[j].dw0, s[j].dw1, s[j].dw2, s[j].dw3);
            mpz_sub(E, X, Y);
            mpz_abs(E, E);
            mpz_set_u256v(G, d.diffDw0, d.diffDw1, d.diffDw2, d.diffDw3);
            CHECK(mpz_cmp(E, G) == 0, "subAbs256x256 diff");
            CHECK(d.swap == (mpz_cmp(Y, X) > 0), "subAbs256x256 swap");

            // subAbs 256x128.
            mpz_t Yl;
            mpz_init(Yl);
            mpz_set_u128v(Yl, s[j].dw0, s[j].dw1);
            Diff256Swap d2 = subAbs_d256swap_256x128(s[i].dw0, s[i].dw1, s[i].dw2, s[i].dw3,
                                                     s[j].dw0, s[j].dw1);
            mpz_sub(E, X, Yl);
            mpz_abs(E, E);
            mpz_set_u256v(G, d2.diffDw0, d2.diffDw1, d2.diffDw2, d2.diffDw3);
            CHECK(mpz_cmp(E, G) == 0, "subAbs256x128 diff");
            CHECK(d2.swap == (mpz_cmp(Yl, X) > 0), "subAbs256x128 swap");
            mpz_clear(Yl);
        }

        // add 256x64.
        for (int k = 0; k < (int)(sizeof(y64s) / sizeof(y64s[0])); k++) {
            mpz_set_u64v(Y, y64s[k]);
            mpz_add(E, X, Y);
            if (mpz_cmp(E, MOD) < 0) {
                mpz_of_U256(G, add_256_256x64(s[i].dw0, s[i].dw1, s[i].dw2, s[i].dw3, y64s[k]));
                CHECK(mpz_cmp(E, G) == 0, "add256x64");
            }
        }
    }

    mpz_clears(X, Y, E, G, MOD, NULL);

    if (failures == 0) {
        printf("u256add: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "u256add: %d failure(s)\n", failures);
    return 1;
}

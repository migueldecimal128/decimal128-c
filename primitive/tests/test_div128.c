// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "BarrettStep.h"
#include "PrimitiveTables.h" // pow5_64, BARRETT_POW5_MU
#include "U128DivRem.h"

static int failures = 0;

int main(void) {
    const int64_t M = -1;
    const int64_t limbs[] = {1, M, (int64_t)0x8000000000000000ULL, 0x0123456789ABCDEFLL,
                             (int64_t)0xDEADBEEFCAFEBABEULL, 7, 1000000};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));

    mpz_t X, Y, EQ, ER, GQ, GR;
    mpz_inits(X, Y, EQ, ER, GQ, GR, NULL);

    // divRem_q128r64: 128 / 64.
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int k = 0; k < nl; k++) {
                mpz_set_u128v(X, limbs[i], limbs[j]);
                mpz_set_u64v(Y, limbs[k]);
                if (mpz_sgn(Y) == 0) {
                    continue;
                }
                mpz_fdiv_qr(EQ, ER, X, Y);
                Quot128Rem64 g = divRem_q128r64_128x64(limbs[i], limbs[j], limbs[k]);
                mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
                mpz_set_u64v(GR, g.remDw0);
                CHECK(mpz_cmp(EQ, GQ) == 0, "q128r64 quot (%d,%d,%d)", i, j, k);
                CHECK(mpz_cmp(ER, GR) == 0, "q128r64 rem (%d,%d,%d)", i, j, k);
            }

    // divRem_q128r128: 128 / 128.
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int k = 0; k < nl; k++)
                for (int l = 0; l < nl; l++) {
                    mpz_set_u128v(X, limbs[i], limbs[j]);
                    mpz_set_u128v(Y, limbs[k], limbs[l]);
                    if (mpz_sgn(Y) == 0) {
                        continue;
                    }
                    mpz_fdiv_qr(EQ, ER, X, Y);
                    Quot128Rem128 g =
                        divRem_q128r128_128x128(limbs[i], limbs[j], limbs[k], limbs[l]);
                    mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
                    mpz_set_u128v(GR, g.remDw0, g.remDw1);
                    CHECK(mpz_cmp(EQ, GQ) == 0, "q128r128 quot (%d,%d,%d,%d)", i, j, k, l);
                    CHECK(mpz_cmp(ER, GR) == 0, "q128r128 rem (%d,%d,%d,%d)", i, j, k, l);
                }

    // barrettStep: single Barrett step over 5^k denominators, full 64-bit dividends.
    {
        uint64_t dws[] = {0, 1, 4, 5, 9, 1000000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL,
                          0x8000000000000000ULL, 0x0123456789ABCDEFULL};
        for (int p = 1; p <= 13; p++) {
            int64_t denom = pow5_64(p);
            int64_t mu = BARRETT_POW5_MU[p];
            for (int d = 0; d < (int)(sizeof(dws) / sizeof(dws[0])); d++) {
                uint64_t dw = dws[d];
                uint64_t eq = dw / (uint64_t)denom;
                uint64_t er = dw % (uint64_t)denom;
                Quot64Rem64 g = divRem_q64r64_64x64x64_mu_barrettStep((int64_t)dw, denom, mu);
                CHECK((uint64_t)g.quotDw0 == eq, "barrettStep quot 5^%d dw=%d", p, d);
                CHECK((uint64_t)g.remDw0 == er, "barrettStep rem 5^%d dw=%d", p, d);
            }
        }
    }

    mpz_clears(X, Y, EQ, ER, GQ, GR, NULL);
    if (failures == 0) {
        printf("div128: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "div128: %d failure(s)\n", failures);
    return 1;
}

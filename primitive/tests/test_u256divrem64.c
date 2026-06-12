// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "U256.h"
#include "U256DivRem64.h"

static int failures = 0;

int main(void) {
    const int64_t M = -1;
    U256 xs[] = {
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {M, M, M, M},
        {M, M, M, 0},
        {0x0123456789ABCDEFLL, M, 7, (int64_t)0xCAFEBABE12345678ULL},
        {M, 0, M, 0},
        {(int64_t)0xFFFFFFFFFFFFFFFFULL, 1, 0, 0}};
    int nx = (int)(sizeof(xs) / sizeof(xs[0]));
    // Divisors: 1, small coefficients, powers of two, 16/32/64-bit widths.
    int64_t ys[] = {1, 2, 3, 100, 65535, (int64_t)0x100000000ULL, 1000000007LL,
                    (int64_t)0xFFFFFFFFFFFFFFFFULL, (int64_t)0x8000000000000000ULL};
    int ny = (int)(sizeof(ys) / sizeof(ys[0]));

    mpz_t X, Y, EQ, ER, GQ, GR;
    mpz_inits(X, Y, EQ, ER, GQ, GR, NULL);

    for (int i = 0; i < nx; i++)
        for (int k = 0; k < ny; k++) {
            mpz_set_u256v(X, xs[i].dw0, xs[i].dw1, xs[i].dw2, xs[i].dw3);
            mpz_set_u64v(Y, ys[k]);
            mpz_fdiv_qr(EQ, ER, X, Y);
            Quot256Rem64 g =
                divRem_q256r64_256x64(xs[i].dw0, xs[i].dw1, xs[i].dw2, xs[i].dw3, ys[k]);
            mpz_set_u256v(GQ, g.quotDw0, g.quotDw1, g.quotDw2, g.quotDw3);
            mpz_set_u64v(GR, g.remDw0);
            CHECK(mpz_cmp(EQ, GQ) == 0, "q256r64 quot x=%d y=%d", i, k);
            CHECK(mpz_cmp(ER, GR) == 0, "q256r64 rem x=%d y=%d", i, k);
        }

    mpz_clears(X, Y, EQ, ER, GQ, GR, NULL);
    if (failures == 0) {
        printf("u256divrem64: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "u256divrem64: %d failure(s)\n", failures);
    return 1;
}

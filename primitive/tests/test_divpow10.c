// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "DivMagic.h"
#include "DivPow10Barrett.h"

static int failures = 0;

int main(void) {
    const int64_t M = -1;
    const int64_t limbs[] = {0, 1, M, (int64_t)0x8000000000000000ULL, 0x0123456789ABCDEFLL,
                             (int64_t)0xDEADBEEFCAFEBABEULL};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));

    mpz_t X, TEN, P, EQ, ER, GQ;
    mpz_inits(X, TEN, P, EQ, ER, GQ, NULL);
    mpz_set_ui(TEN, 10);

    // --- div1e1 magic: x / 10 with residue ---
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++) {
            mpz_set_u128v(X, limbs[i], limbs[j]);
            mpz_fdiv_qr(EQ, ER, X, TEN);
            Quot128Residue g = div1e1_q128res_128_magic(limbs[i], limbs[j]);
            mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
            CHECK(mpz_cmp(EQ, GQ) == 0, "magic quot (%d,%d)", i, j);
            CHECK(g.residue == expected_residue(ER, TEN), "magic residue (%d,%d)", i, j);
        }

    // --- exact-remainder Barrett: x / 10^p, p in 1..13 ---
    for (int i = 0; i < nl; i++)
        for (int j = 0; j < nl; j++)
            for (int p = 1; p <= BARRETT_POW10_MAX; p++) {
                mpz_set_u128v(X, limbs[i], limbs[j]);
                mpz_ui_pow_ui(P, 10, (unsigned long)p);
                mpz_fdiv_qr(EQ, ER, X, P);
                Quot128Rem64 g = divPow10_q128r64_128_barrett(limbs[i], limbs[j], p);
                mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
                CHECK(mpz_cmp(EQ, GQ) == 0, "barrett quot (%d,%d) p=%d", i, j, p);
                // remainder < 10^13 < 2^64, fits one dword
                mpz_t GR;
                mpz_init(GR);
                mpz_set_u64v(GR, g.remDw0);
                CHECK(mpz_cmp(ER, GR) == 0, "barrett rem (%d,%d) p=%d", i, j, p);
                mpz_clear(GR);
            }

    // (The rrmp10 family was retired in D47; the 256-bit-dividend divPow10 path
    // is now the recipmul kernel, validated in test_divpow10_recipmul256.c.)

    mpz_clears(X, TEN, P, EQ, ER, GQ, NULL);
    if (failures == 0) {
        printf("divpow10: all checks passed (magic + exact-remainder barrett)\n");
        return 0;
    }
    fprintf(stderr, "divpow10: %d failure(s)\n", failures);
    return 1;
}

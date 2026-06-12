// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "DivMagic.h"
#include "DivPow10Barrett.h"
#include "Rrmp10Kernel.h"
#include "Rrmp10Tables.h" // RRMP10_PARAMS

static int failures = 0;

// Build the smallest q-digit "rich" value: digits cycling 1234567890.
static void rich_qdigit(mpz_t out, int q) {
    char buf[80];
    const char *pat = "1234567890";
    for (int i = 0; i < q; i++) {
        buf[i] = pat[i % 10];
    }
    buf[q] = '\0';
    mpz_set_str(out, buf, 10);
}

int main(void) {
    const int64_t M = -1;
    const int64_t limbs[] = {0, 1, M, (int64_t)0x8000000000000000ULL, 0x0123456789ABCDEFLL,
                             (int64_t)0xDEADBEEFCAFEBABEULL};
    const int nl = (int)(sizeof(limbs) / sizeof(limbs[0]));

    mpz_t X, TEN, P, EQ, ER, GQ, MOD128;
    mpz_inits(X, TEN, P, EQ, ER, GQ, MOD128, NULL);
    mpz_set_ui(MOD128, 1);
    mpz_mul_2exp(MOD128, MOD128, 128);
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

    // --- rrmp10: drive (q, K) -> pIndex through the lookup tables, exactly as
    // core dispatches. Three families: the 128-bit path (q in 21..38, reducing
    // by K in 20..q-1) and the 256-bit path with reduction targets 34 and 38. ---
    int rrmpCases = 0;
    for (int family = 0; family < 3; family++) {
        int qLo, qHi;
        if (family == 0) {
            qLo = 21;
            qHi = 38; // 128 path
        } else if (family == 1) {
            qLo = 54;
            qHi = 77; // 256 path, reduce to 34
        } else {
            qLo = 58;
            qHi = 77; // 256 path, reduce to 38
        }
        for (int q = qLo; q <= qHi; q++) {
            // Enumerate the K values this family exercises for digitLen q, and the
            // matching pIndex from the lookup tables.
            int kFirst, kLast;
            if (family == 0) {
                kFirst = 20;
                kLast = q - 1; // 128 row q has entries for K = 20..q-1
            } else if (family == 1) {
                kFirst = kLast = q - 34; // reduce to 34 digits
            } else {
                kFirst = kLast = q - 38; // reduce to 38 digits
            }
            for (int K = kFirst; K <= kLast; K++) {
                int pIndex;
                if (family == 0) {
                    pIndex = rrmp10Lookup128((q - 21) * (q - 20) / 2 + (K - 20));
                } else if (family == 1) {
                    pIndex = rrmp10Lookup256_34(q - 54);
                } else {
                    pIndex = rrmp10Lookup256_38(q - 58);
                }

                mpz_ui_pow_ui(P, 10, (unsigned long)K); // 10^K
                mpz_t base, m, low, R, half;
                mpz_inits(base, m, low, R, half, NULL);
                rich_qdigit(base, q);
                mpz_fdiv_q_ui(half, P, 2); // 10^K / 2

                mpz_t rtgts[6];
                for (int r = 0; r < 6; r++) {
                    mpz_init(rtgts[r]);
                }
                mpz_set_ui(rtgts[0], 0);
                mpz_set_ui(rtgts[1], 1);
                mpz_sub_ui(rtgts[2], half, 1);
                mpz_set(rtgts[3], half);
                mpz_add_ui(rtgts[4], half, 1);
                mpz_sub_ui(rtgts[5], P, 1);

                for (int r = 0; r < 6; r++) {
                    if (mpz_sgn(rtgts[r]) < 0 || mpz_cmp(rtgts[r], P) >= 0) {
                        continue;
                    }
                    // m = base with its low K digits replaced by rtgt.
                    mpz_fdiv_r(low, base, P);
                    mpz_sub(m, base, low);
                    mpz_add(m, m, rtgts[r]);
                    mpz_fdiv_qr(EQ, R, m, P);
                    int expRes = expected_residue(R, P);
                    int64_t L[4];
                    mpz_get_limbs(m, L, 4);

                    Quot128Residue g;
                    if (family == 0) {
                        g = divPow10_q128res_128_rrmp10(L[0], L[1], pIndex, K);
                    } else {
                        g = divPow10_q128res_256_rrmp10(L[0], L[1], L[2], L[3], pIndex, K);
                    }
                    mpz_set_u128v(GQ, g.quotDw0, g.quotDw1);
                    CHECK(mpz_cmp(EQ, GQ) == 0, "rrmp10 quot fam=%d q=%d K=%d r=%d", family, q, K, r);
                    CHECK(g.residue == expRes, "rrmp10 residue fam=%d q=%d K=%d r=%d", family, q, K,
                          r);
                    rrmpCases++;
                }
                for (int r = 0; r < 6; r++) {
                    mpz_clear(rtgts[r]);
                }
                mpz_clears(base, m, low, R, half, NULL);
            }
        }
    }

    mpz_clears(X, TEN, P, EQ, ER, GQ, MOD128, NULL);
    if (failures == 0) {
        printf("divpow10: all checks passed (%d rrmp10 cases)\n", rrmpCases);
        return 0;
    }
    fprintf(stderr, "divpow10: %d failure(s)\n", failures);
    return 1;
}

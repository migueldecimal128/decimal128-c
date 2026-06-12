// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "U128Strip.h"

static int failures = 0;

int main(void) {
    mpz_t C, T, TEN, EXP, GOT, MOD128;
    mpz_inits(C, T, TEN, EXP, GOT, MOD128, NULL);
    mpz_set_ui(TEN, 10);
    mpz_set_ui(MOD128, 1);
    mpz_mul_2exp(MOD128, MOD128, 128);

    // Bases with no trailing zero digit (so all trailing zeros come from 10^z).
    const char *bases[] = {"1", "7", "123456789", "9999999999999", "13579", "271828182845904523"};
    int nb = (int)(sizeof(bases) / sizeof(bases[0]));
    int maxes[] = {0, 1, 5, 13, 20, 40};
    int nm = (int)(sizeof(maxes) / sizeof(maxes[0]));

    for (int b = 0; b < nb; b++)
        for (int z = 0; z <= 38; z++) {
            mpz_set_str(C, bases[b], 10);
            mpz_ui_pow_ui(EXP, 10, (unsigned long)z);
            mpz_mul(C, C, EXP); // base * 10^z
            if (mpz_cmp(C, MOD128) >= 0 || mpz_sgn(C) == 0) {
                continue;
            }
            for (int m = 0; m < nm; m++) {
                int maxToStrip = maxes[m];
                // Oracle: peel trailing zero digits, capped at maxToStrip.
                mpz_set(T, C);
                int count = 0;
                while (count < maxToStrip) {
                    mpz_t q, r;
                    mpz_inits(q, r, NULL);
                    mpz_fdiv_qr(q, r, T, TEN);
                    int isZeroDigit = (mpz_sgn(r) == 0);
                    if (isZeroDigit) {
                        mpz_set(T, q);
                        count++;
                    }
                    mpz_clears(q, r, NULL);
                    if (!isZeroDigit) {
                        break;
                    }
                }
                int64_t L[2];
                mpz_get_limbs(C, L, 2);
                Stripped128StripCount g = strip_s128sc_128(L[0], L[1], maxToStrip);
                mpz_set_u128v(GOT, g.strippedDw0, g.strippedDw1);
                CHECK(mpz_cmp(T, GOT) == 0, "strip value b=%d z=%d max=%d", b, z, maxToStrip);
                CHECK(g.stripCount == count, "strip count b=%d z=%d max=%d", b, z, maxToStrip);
            }
        }

    mpz_clears(C, T, TEN, EXP, GOT, MOD128, NULL);
    if (failures == 0) {
        printf("strip: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "strip: %d failure(s)\n", failures);
    return 1;
}

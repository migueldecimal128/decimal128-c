// SPDX-License-Identifier: MIT
#include <stdlib.h>
#include <string.h>

#include "test_util.h"
#include "CalcBitLenDigitLen.h"

static int failures = 0;

// Exact decimal digit count (mpz_sizeinbase may overshoot by 1 for base 10).
static int decimal_digits(mpz_t x) {
    char *s = mpz_get_str(NULL, 10, x);
    int n = (int)strlen(s);
    free(s);
    return n;
}

int main(void) {
    mpz_t X, P, MOD128, MOD256;
    mpz_inits(X, P, MOD128, MOD256, NULL);
    mpz_set_ui(MOD128, 1);
    mpz_mul_2exp(MOD128, MOD128, 128);
    mpz_set_ui(MOD256, 1);
    mpz_mul_2exp(MOD256, MOD256, 256);

    // Sweep 10^p, 10^p +/- 1, and 2^b boundaries across both widths.
    for (int p = 0; p <= 77; p++) {
        mpz_ui_pow_ui(P, 10, (unsigned long)p);
        int64_t deltas[] = {0, -1, 1, 5};
        for (int d = 0; d < (int)(sizeof(deltas) / sizeof(deltas[0])); d++) {
            mpz_set(X, P);
            if (deltas[d] >= 0) {
                mpz_add_ui(X, X, (unsigned long)deltas[d]);
            } else {
                mpz_sub_ui(X, X, (unsigned long)(-deltas[d]));
            }
            if (mpz_sgn(X) <= 0) {
                continue; // length is defined for nonzero magnitudes
            }
            int eBit = (int)mpz_sizeinbase(X, 2);
            int eDig = decimal_digits(X);
            int64_t L[4];
            mpz_get_limbs(X, L, 4);

            if (mpz_cmp(X, MOD128) < 0) {
                CHECK(bitLen_int_128(L[0], L[1]) == eBit, "bitLen128 10^%d+%lld", p,
                      (long long)deltas[d]);
                CHECK(digitLen_int_128(L[0], L[1]) == eDig, "digitLen128 10^%d+%lld", p,
                      (long long)deltas[d]);
            }
            if (mpz_cmp(X, MOD256) < 0) {
                CHECK(bitLen_int_256(L[0], L[1], L[2], L[3]) == eBit, "bitLen256 10^%d+%lld", p,
                      (long long)deltas[d]);
                CHECK(digitLen_int_256(L[0], L[1], L[2], L[3]) == eDig, "digitLen256 10^%d+%lld", p,
                      (long long)deltas[d]);
            }
        }
    }

    // Pure powers of two, both widths.
    for (int b = 0; b < 256; b++) {
        mpz_set_ui(X, 1);
        mpz_mul_2exp(X, X, b);
        int eBit = (int)mpz_sizeinbase(X, 2);
        int eDig = decimal_digits(X);
        int64_t L[4];
        mpz_get_limbs(X, L, 4);
        if (b < 128) {
            CHECK(bitLen_int_128(L[0], L[1]) == eBit, "bitLen128 2^%d", b);
            CHECK(digitLen_int_128(L[0], L[1]) == eDig, "digitLen128 2^%d", b);
        }
        CHECK(bitLen_int_256(L[0], L[1], L[2], L[3]) == eBit, "bitLen256 2^%d", b);
        CHECK(digitLen_int_256(L[0], L[1], L[2], L[3]) == eDig, "digitLen256 2^%d", b);
    }

    mpz_clears(X, P, MOD128, MOD256, NULL);
    if (failures == 0) {
        printf("length: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "length: %d failure(s)\n", failures);
    return 1;
}

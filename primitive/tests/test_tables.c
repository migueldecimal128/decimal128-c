// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "PrimitiveTables.h"

static int failures = 0;

int main(void) {
    mpz_t E, G;
    mpz_inits(E, G, NULL);

    // Region A: 10^0..10^38, one native u128 per value at index p. Checked via
    // both the raw element and the dword accessors.
    for (int p = 0; p <= 38; p++) {
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u128v(G, pow10_128_dw0(p), pow10_128_dw1(p));
        CHECK(mpz_cmp(E, G) == 0, "POW10[%d]", p);
#if DECIMAL128_NATIVE_UINT128
        CHECK(POW10[p] == (unsigned __int128)((((unsigned __int128)(uint64_t)pow10_128_dw1(p)) << 64)
                                              | (uint64_t)pow10_128_dw0(p)),
              "POW10 raw[%d]", p);
#else
        CHECK(POW10[p << 1] == pow10_128_dw0(p) && POW10[(p << 1) | 1] == pow10_128_dw1(p),
              "POW10 raw[%d]", p);
#endif
    }

    // Region B: 10^39..10^77 as (lo128, hi128) pairs, read via the dword accessors
    // (quad index b = p - 39).
    for (int p = 39; p <= 77; p++) {
        int b = p - 39;
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u256v(G, pow10_256_dw0(b), pow10_256_dw1(b), pow10_256_dw2(b), pow10_256_dw3(b));
        CHECK(mpz_cmp(E, G) == 0, "POW10 quad[%d]", p);
    }

    // POW5_64 (5^0..5^13) in its own store, read via pow5_64().
    for (int p = 0; p <= 13; p++) {
        mpz_ui_pow_ui(E, 5, (unsigned long)p);
        mpz_set_si(G, (long)pow5_64(p));
        CHECK(mpz_cmp(E, G) == 0, "POW5_64[%d]", p);
    }

    // POW10 tail: indices 117..127 are zero padding.
    for (int i = 117; i <= 127; i++) {
#if DECIMAL128_NATIVE_UINT128
        CHECK(POW10[i] == 0, "POW10 tail %d nonzero", i);
#else
        CHECK(POW10[i << 1] == 0 && POW10[(i << 1) | 1] == 0, "POW10 tail %d nonzero", i);
#endif
    }

    mpz_clears(E, G, NULL);
    if (failures == 0) {
        printf("tables: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "tables: %d failure(s)\n", failures);
    return 1;
}

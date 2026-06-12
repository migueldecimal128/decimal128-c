// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "PrimitiveTables.h"

static int failures = 0;

int main(void) {
    mpz_t E, G;
    mpz_inits(E, G, NULL);

    // POW10: 10^0..10^38 as (lo, hi) pairs.
    for (int p = 0; p <= 38; p++) {
        int i = p << 1;
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u128v(G, POW10[i], POW10[i | 1]);
        CHECK(mpz_cmp(E, G) == 0, "POW10[%d]", p);
    }
    // POW10 tail 10^39..10^63 slots must be zero.
    for (int p = 39; p <= 63; p++) {
        int i = p << 1;
        CHECK(POW10[i] == 0 && POW10[i | 1] == 0, "POW10 tail %d nonzero", p);
    }

    // POW10_256: 10^39..10^77 as (dw0..dw3) quads.
    for (int p = 39; p <= 77; p++) {
        int b = (p - 39) << 2;
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u256v(G, POW10_256[b], POW10_256[b | 1], POW10_256[b | 2], POW10_256[b | 3]);
        CHECK(mpz_cmp(E, G) == 0, "POW10_256[%d]", p);
    }

    mpz_clears(E, G, NULL);
    if (failures == 0) {
        printf("tables: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "tables: %d failure(s)\n", failures);
    return 1;
}

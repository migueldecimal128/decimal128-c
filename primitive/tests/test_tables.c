// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "PrimitiveTables.h"

static int failures = 0;

int main(void) {
    mpz_t E, G;
    mpz_inits(E, G, NULL);

    // Region A: POW10[0..77] holds 10^0..10^38 as (lo, hi) pairs at offset (p<<1).
    for (int p = 0; p <= 38; p++) {
        int i = p << 1;
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u128v(G, POW10[i], POW10[i | 1]);
        CHECK(mpz_cmp(E, G) == 0, "POW10[%d]", p);
    }

    // Region B: POW10[POW10_QUAD_BASE + ...] holds 10^39..10^77 as (dw0..dw3)
    // quads at offset POW10_QUAD_BASE + ((p-39)<<2).
    for (int p = 39; p <= 77; p++) {
        int b = POW10_QUAD_BASE + ((p - 39) << 2);
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u256v(G, POW10[b], POW10[b + 1], POW10[b + 2], POW10[b + 3]);
        CHECK(mpz_cmp(E, G) == 0, "POW10 quad[%d]", p);
    }

    // Tail: offsets 234..255 are 22 longs of zero padding.
    for (int i = 234; i <= 255; i++) {
        CHECK(POW10[i] == 0, "POW10 tail %d nonzero", i);
    }

    mpz_clears(E, G, NULL);
    if (failures == 0) {
        printf("tables: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "tables: %d failure(s)\n", failures);
    return 1;
}

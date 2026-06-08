// SPDX-License-Identifier: MIT
#include "death_test.h"
#include "mulpow10.h"

static int failures = 0;

int main(void) {
    // pow10 > 77 exceeds the table-backed maximum.
    EXPECT_TRAP("mulPow10_256_128 pow10>77", mulPow10_256_128(1, 0, 78));
    EXPECT_TRAP("mulPow10_256_256 pow10>77", mulPow10_256_256(1, 0, 0, 0, 78));
    // Negative pow10 violates the 256_256 precondition.
    EXPECT_TRAP("mulPow10_256_256 pow10<0", mulPow10_256_256(1, 0, 0, 0, -1));
    // In-range exponent but the product overflows 256 bits: (2^256-1) * 10.
    EXPECT_TRAP("mulPow10_256_256 overflow", mulPow10_256_256(-1, -1, -1, -1, 1));

    if (failures == 0) {
        printf("mulpow10 traps: all checks passed\n");
        return 0;
    }
    return 1;
}

// SPDX-License-Identifier: MIT
#include "death_test.h"
#include "u256mul.h"

static int failures = 0;

int main(void) {
    // (2^256-1) * 2 overflows.
    EXPECT_TRAP("mul256x64 overflow", mul_256_256x64(-1, -1, -1, -1, 2));
    // (2^256-1) * (2^128-1) overflows.
    EXPECT_TRAP("mul256x128 overflow", mul_256_256x128(-1, -1, -1, -1, -1, -1));
    // 2^200 * 2^200 = 2^400 overflows (bit 200 lives in limb 3, bit 8).
    EXPECT_TRAP("mul256x256 overflow",
                mul_256_256x256(0, 0, 0, 1LL << 8, 0, 0, 0, 1LL << 8));

    if (failures == 0) {
        printf("u256mul traps: all checks passed\n");
        return 0;
    }
    return 1;
}

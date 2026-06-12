// SPDX-License-Identifier: MIT
#include "death_test.h"
#include "U128DivRem.h"
#include "U256DivRem64.h"

static int failures = 0;

int main(void) {
    // Division by zero traps (demand / impossible).
    EXPECT_TRAP("q128r64 div0", divRem_q128r64_128x64(5, 0, 0));
    EXPECT_TRAP("q128r128 div0", divRem_q128r128_128x128(5, 0, 0, 0));
    EXPECT_TRAP("q256r64 div0", divRem_q256r64_256x64(5, 0, 0, 0, 0));

    if (failures == 0) {
        printf("div traps: all checks passed\n");
        return 0;
    }
    return 1;
}

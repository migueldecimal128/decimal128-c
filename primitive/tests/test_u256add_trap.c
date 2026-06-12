// SPDX-License-Identifier: MIT
#include "death_test.h"
#include "U256AddSub.h"

static int failures = 0;

int main(void) {
    EXPECT_TRAP("add256x256 overflow", add_256_256x256(-1, -1, -1, -1, 1, 0, 0, 0));
    EXPECT_TRAP("add256x128 overflow", add_256_256x128(-1, -1, -1, -1, 1, 0));
    EXPECT_TRAP("add256x64 overflow", add_256_256x64(-1, -1, -1, -1, 1));
    EXPECT_TRAP("sub256x256 underflow", sub_256_256x256(0, 0, 0, 0, 1, 0, 0, 0));

    if (failures == 0) {
        printf("u256add traps: all checks passed\n");
        return 0;
    }
    return 1;
}

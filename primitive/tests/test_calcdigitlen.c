// SPDX-License-Identifier: MIT
#include <limits.h>

#include "test_util.h"
#include "CalcBitLenDigitLen.h"

static int failures = 0;

// Reference: decimal digit count, with digitLen(0) == 0 (matches Swift's
// leadingZeroBitCount path).
static int expected_digitlen(unsigned int x) {
    if (x == 0) {
        return 0;
    }
    int d = 0;
    while (x != 0) {
        d += 1;
        x /= 10;
    }
    return d;
}

int main(void) {
    // Exhaustive small range across the 0/1/2/3/4-digit boundaries.
    for (int x = 0; x <= 100000; x++) {
        CHECK(calcDigitLenInt(x) == expected_digitlen((unsigned int)x),
              "calcDigitLenInt(%d)", x);
    }

    // Powers of ten and their neighbours up to INT_MAX (10 digits).
    int p10 = 1;
    for (int d = 1; d <= 9; d++) {
        p10 *= 10;
        CHECK(calcDigitLenInt(p10 - 1) == d, "10^%d - 1", d);
        CHECK(calcDigitLenInt(p10) == d + 1, "10^%d", d);
        CHECK(calcDigitLenInt(p10 + 1) == d + 1, "10^%d + 1", d);
    }

    // INT_MAX = 2147483647 has 10 digits.
    CHECK(calcDigitLenInt(INT_MAX) == 10, "INT_MAX");
    CHECK(calcDigitLenInt(1000000000) == 10, "10^9");

    if (failures == 0) {
        printf("calcdigitlen: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "calcdigitlen: %d failure(s)\n", failures);
    return 1;
}

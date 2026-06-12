// SPDX-License-Identifier: MIT
#include <stdio.h>

#include "Comparison754.h"
#include "Exception754.h"
#include "InvalidCause.h"
#include "ParseStatus.h"

// Phase A enum tier: the load-bearing values and the two helper functions. No
// GMP oracle needed.
static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

int main(void) {
    // Exception754 bit positions are part of the on-the-wire flag encoding.
    CHECK(EXC754_INVALID_OPERATION == 0, "INVALID_OPERATION");
    CHECK(EXC754_DIVISION_BY_ZERO == 1, "DIVISION_BY_ZERO");
    CHECK(EXC754_OVERFLOW == 2, "OVERFLOW");
    CHECK(EXC754_UNDERFLOW == 3, "UNDERFLOW");
    CHECK(EXC754_INEXACT == 4, "INEXACT");

    CHECK(exception754_mask(EXC754_INVALID_OPERATION) == 0x01, "mask inv");
    CHECK(exception754_mask(EXC754_DIVISION_BY_ZERO) == 0x02, "mask divz");
    CHECK(exception754_mask(EXC754_OVERFLOW) == 0x04, "mask ovf");
    CHECK(exception754_mask(EXC754_UNDERFLOW) == 0x08, "mask unf");
    CHECK(exception754_mask(EXC754_INEXACT) == 0x10, "mask inx");

    // Comparison754 tri-state boundary codes.
    CHECK(CMP754_LT == 0, "LT");
    CHECK(CMP754_EQ == 1, "EQ");
    CHECK(CMP754_GT == 2, "GT");
    CHECK(CMP754_UNORDERED == 3, "UNORDERED");

    CHECK(comparison754_fromSignum(-1) == CMP754_LT, "fromSignum -1");
    CHECK(comparison754_fromSignum(0) == CMP754_EQ, "fromSignum 0");
    CHECK(comparison754_fromSignum(1) == CMP754_GT, "fromSignum 1");

    // ParseStatus / InvalidCause are diagnostic tags: confirm they are distinct
    // and the ordering anchors hold (SUCCESS last; the parse causes contiguous).
    CHECK(PARSE_STATUS_EMPTY_STRING == 0, "PARSE_STATUS_EMPTY_STRING first");
    CHECK(PARSE_STATUS_SUCCESS == 9, "PARSE_STATUS_SUCCESS last");
    CHECK(INVALID_CAUSE_NAN_OPERAND == 0, "INVALID_CAUSE_NAN_OPERAND first");
    CHECK(INVALID_CAUSE_OTHER == 34, "INVALID_CAUSE_OTHER last");
    CHECK(INVALID_CAUSE_SNAN_OPERAND != INVALID_CAUSE_NAN_OPERAND, "distinct causes");

    if (failures == 0) {
        printf("enums: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "enums: %d failure(s)\n", failures);
    return 1;
}

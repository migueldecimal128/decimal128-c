// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256ADDSUB_H
#define DECIMAL128C_PRIMITIVE_U256ADDSUB_H

#include <stdint.h>

#include "Diff256Swap.h"
#include "U256.h"

// The U256 add/sub/subAbs family (PrimitiveLayer.md Section 4.2). C works on
// the two 128-bit halves with __builtin_add_overflow / __builtin_sub_overflow
// (the C analog of Swift's addingReportingOverflow). The add/sub forms TRAP
// where the result must fit (parent Section 4.2).

U256 add_256_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1);
U256 add_256_256x64(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int64_t y);
U256 add_256_256x128(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1);
U256 add_256_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3);
U256 sub_256_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                     int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3);
Diff256Swap subAbs_d256swap_256x128(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                    int64_t yDw0, int64_t yDw1);
Diff256Swap subAbs_d256swap_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                    int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3);

#endif

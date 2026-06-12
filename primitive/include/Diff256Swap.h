// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIFF256SWAP_H
#define DECIMAL128C_PRIMITIVE_DIFF256SWAP_H

#include <stdbool.h>
#include <stdint.h>

// Result aggregate for the 256-bit subAbs family (PrimitiveLayer.md D2):
// |x - y| paired with whether the operands were swapped (y > x). Returned by
// value (§5.1).
typedef struct {
    int64_t diffDw0;
    int64_t diffDw1;
    int64_t diffDw2;
    int64_t diffDw3;
    bool swap;
} Diff256Swap;

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIFF128SWAP_H
#define DECIMAL128C_PRIMITIVE_DIFF128SWAP_H

#include <stdbool.h>
#include <stdint.h>

// Result aggregate for the 128-bit subAbs form (PrimitiveLayer.md D2, D14):
// |x - y| paired with a flag reporting whether the operands were swapped
// (y > x). A plain struct, returned by value (Swift/C value-return, §5.1).
typedef struct {
    int64_t diffDw0;
    int64_t diffDw1;
    bool swap;
} Diff128Swap;

#endif

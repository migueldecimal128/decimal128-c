// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U128DIVREM_H
#define DECIMAL128C_PRIMITIVE_U128DIVREM_H

#include <stdint.h>

#include "Quot128Rem128.h"
#include "Quot128Rem64.h"
#include "U128.h" // u128_pack / u128_unpack
#include "Verify.h"

// The 128-bit divRem family (PrimitiveLayer.md Section 4.2). Where Swift's
// JVM-family reference composes from a 128/64 kernel, C divides natively: the
// unsigned __int128 extension gives 128/128 quotient and remainder directly.

// Returns (x / y, x % y) for a 64-bit divisor; y nonzero.
static inline Quot128Rem64 divRem_q128r64_128x64(int64_t xDw0, int64_t xDw1, int64_t y) {
    demand("division by zero", y != 0);
    unsigned __int128 x = u128_pack(xDw0, xDw1);
    uint64_t uy = (uint64_t)y;
    U128 q = u128_unpack(x / uy);
    uint64_t r = (uint64_t)(x % uy);
    Quot128Rem64 result = {.quotDw0 = q.dw0, .quotDw1 = q.dw1, .remDw0 = (int64_t)r};
    return result;
}

// Returns (x / y, x % y); y nonzero (D15).
static inline Quot128Rem128 divRem_q128r128_128x128(int64_t xDw0, int64_t xDw1,
                                                    int64_t yDw0, int64_t yDw1) {
    unsigned __int128 y = u128_pack(yDw0, yDw1);
    demand("division by zero", y != 0);
    unsigned __int128 x = u128_pack(xDw0, xDw1);
    U128 q = u128_unpack(x / y);
    U128 r = u128_unpack(x % y);
    Quot128Rem128 result = {.quotDw0 = q.dw0, .quotDw1 = q.dw1, .remDw0 = r.dw0, .remDw1 = r.dw1};
    return result;
}

#endif

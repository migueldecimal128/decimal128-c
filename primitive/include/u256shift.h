// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256SHIFT_H
#define DECIMAL128C_PRIMITIVE_U256SHIFT_H

#include <stdint.h>

#include "u128.h" // u128_pack
#include "u256.h"
#include "verify.h"

// The U256 shift family (PrimitiveLayer.md Section 4.2). C works on the two
// 128-bit halves (lo = dw0,dw1; hi = dw2,dw3) via the native unsigned
// __int128 extension -- there is no native 256-bit type, so the shift spans
// the halves explicitly. Logical (unsigned) shifts throughout.

// x << 1.
static inline U256 shl1_256_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3) {
    unsigned __int128 lo = u128_pack(xDw0, xDw1);
    unsigned __int128 hi = u128_pack(xDw2, xDw3);
    return u256_from_halves(lo << 1, (hi << 1) | (lo >> 127));
}

// x >> 1 (logical).
static inline U256 shr1_256_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3) {
    unsigned __int128 lo = u128_pack(xDw0, xDw1);
    unsigned __int128 hi = u128_pack(xDw2, xDw3);
    return u256_from_halves((lo >> 1) | (hi << 127), hi >> 1);
}

// x >> n (logical); n in 0..<256.
static inline U256 shr_256_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int n) {
    verify("", n >= 0 && n < 256);
    unsigned __int128 lo = u128_pack(xDw0, xDw1);
    unsigned __int128 hi = u128_pack(xDw2, xDw3);
    if (n == 0) {
        return u256_from_halves(lo, hi);
    }
    if (n < 128) {
        // 128 - n is in 1..127 here, so neither shift hits the 128-bit UB edge.
        return u256_from_halves((lo >> n) | (hi << (128 - n)), hi >> n);
    }
    // 128 <= n < 256: result fits in the low half.
    return u256_from_halves(hi >> (n - 128), 0);
}

#endif

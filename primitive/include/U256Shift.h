// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256SHIFT_H
#define DECIMAL128C_PRIMITIVE_U256SHIFT_H

#include <stdint.h>

#include "U128.h" // u128_pack
#include "U256.h"
#include "Verify.h"

// The U256 shift family (PrimitiveLayer.md Section 4.2). The native backend
// works on the two 128-bit halves (lo = dw0,dw1; hi = dw2,dw3) via `unsigned
// __int128`; the synth backend (MSVC) funnels across the four dwords. There is
// no native 256-bit type either way. Logical (unsigned) shifts throughout.

// x << 1.
static inline U256 shl1_256_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3) {
#if DECIMAL128_NATIVE_UINT128
    unsigned __int128 lo = u128_pack(xDw0, xDw1);
    unsigned __int128 hi = u128_pack(xDw2, xDw3);
    return u256_from_halves(lo << 1, (hi << 1) | (lo >> 127));
#else
    uint64_t d0 = (uint64_t)xDw0, d1 = (uint64_t)xDw1, d2 = (uint64_t)xDw2, d3 = (uint64_t)xDw3;
    U256 r = {.dw0 = (int64_t)(d0 << 1),
              .dw1 = (int64_t)((d1 << 1) | (d0 >> 63)),
              .dw2 = (int64_t)((d2 << 1) | (d1 >> 63)),
              .dw3 = (int64_t)((d3 << 1) | (d2 >> 63))};
    return r;
#endif
}

// x >> 1 (logical).
static inline U256 shr1_256_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3) {
#if DECIMAL128_NATIVE_UINT128
    unsigned __int128 lo = u128_pack(xDw0, xDw1);
    unsigned __int128 hi = u128_pack(xDw2, xDw3);
    return u256_from_halves((lo >> 1) | (hi << 127), hi >> 1);
#else
    uint64_t d0 = (uint64_t)xDw0, d1 = (uint64_t)xDw1, d2 = (uint64_t)xDw2, d3 = (uint64_t)xDw3;
    U256 r = {.dw0 = (int64_t)((d0 >> 1) | (d1 << 63)),
              .dw1 = (int64_t)((d1 >> 1) | (d2 << 63)),
              .dw2 = (int64_t)((d2 >> 1) | (d3 << 63)),
              .dw3 = (int64_t)(d3 >> 1)};
    return r;
#endif
}

// x >> n (logical); n in 0..<256.
static inline U256 shr_256_256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int n) {
    verify("", n >= 0 && n < 256);
#if DECIMAL128_NATIVE_UINT128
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
#else
    // Limb + bit decomposition; the bitShift==0 guard avoids the <<64 UB edge.
    uint64_t src[4] = {(uint64_t)xDw0, (uint64_t)xDw1, (uint64_t)xDw2, (uint64_t)xDw3};
    uint64_t out[4] = {0, 0, 0, 0};
    int limbShift = n >> 6;
    int bitShift = n & 63;
    int i = 0;
    while ((i + limbShift) < 4) {
        uint64_t part = src[i + limbShift] >> bitShift;
        if ((bitShift != 0) && ((i + limbShift + 1) < 4)) {
            part |= src[i + limbShift + 1] << (64 - bitShift);
        }
        out[i] = part;
        i += 1;
    }
    U256 r = {.dw0 = (int64_t)out[0], .dw1 = (int64_t)out[1],
              .dw2 = (int64_t)out[2], .dw3 = (int64_t)out[3]};
    return r;
#endif
}

#endif

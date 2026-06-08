// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U128_H
#define DECIMAL128C_PRIMITIVE_U128_H

#include <stdint.h>

#include "diff128swap.h"
#include "verify.h"

// U128 - a pure 128-bit arithmetic magnitude (XPlatformCoreArchitecture
// Section 4.2). A struct of two signed int64_t dwords, dw0 least significant
// (D23). The dword field list is the uniform cross-platform surface; C reaches
// 128-bit arithmetic through the native unsigned __int128 extension (§8.2).
typedef struct {
    int64_t dw0;
    int64_t dw1;
} U128;

// Pack/unpack between the dword surface and a native unsigned __int128. The
// compiler is expected to fuse these to nothing.
static inline unsigned __int128 u128_pack(int64_t dw0, int64_t dw1) {
    return ((unsigned __int128)(uint64_t)dw1 << 64) | (uint64_t)dw0;
}

static inline U128 u128_unpack(unsigned __int128 v) {
    U128 r = {.dw0 = (int64_t)(uint64_t)v, .dw1 = (int64_t)(uint64_t)(v >> 64)};
    return r;
}

// The U128 core vocabulary (PrimitiveLayer.md Section 5, D5): the operations
// through which core expresses all 128-bit arithmetic. Limb forms (D24); the
// arithmetic ops are WRAPPING (native __int128 +/-/* wrap mod 2^128).

static inline U128 fromLoHi_128_64x64(int64_t dw0, int64_t dw1) {
    U128 r = {.dw0 = dw0, .dw1 = dw1};
    return r;
}

static inline U128 add_128_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    return u128_unpack(u128_pack(xDw0, xDw1) + u128_pack(yDw0, yDw1));
}

static inline U128 sub_128_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    return u128_unpack(u128_pack(xDw0, xDw1) - u128_pack(yDw0, yDw1));
}

static inline U128 mul_128_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    return u128_unpack(u128_pack(xDw0, xDw1) * u128_pack(yDw0, yDw1));
}

static inline U128 shl_128_128(int64_t xDw0, int64_t xDw1, int n) {
    verify("", n >= 0 && n < 128);
    return u128_unpack(u128_pack(xDw0, xDw1) << n);
}

static inline U128 shr_128_128(int64_t xDw0, int64_t xDw1, int n) {
    verify("", n >= 0 && n < 128);
    return u128_unpack(u128_pack(xDw0, xDw1) >> n); // logical: unsigned __int128
}

static inline U128 and_128_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    U128 r = {.dw0 = xDw0 & yDw0, .dw1 = xDw1 & yDw1};
    return r;
}

static inline U128 or_128_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    U128 r = {.dw0 = xDw0 | yDw0, .dw1 = xDw1 | yDw1};
    return r;
}

static inline U128 xor_128_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    U128 r = {.dw0 = xDw0 ^ yDw0, .dw1 = xDw1 ^ yDw1};
    return r;
}

static inline U128 not_128_128(int64_t xDw0, int64_t xDw1) {
    U128 r = {.dw0 = ~xDw0, .dw1 = ~xDw1};
    return r;
}

// -1/0/+1 unsigned 128-bit compare.
static inline int cmp_int_128x128(int64_t xDw0, int64_t xDw1, int64_t yDw0, int64_t yDw1) {
    unsigned __int128 x = u128_pack(xDw0, xDw1);
    unsigned __int128 y = u128_pack(yDw0, yDw1);
    return (x < y) ? -1 : (x == y) ? 0 : 1;
}

static inline bool isZero_bool_128(int64_t xDw0, int64_t xDw1) {
    return (xDw0 | xDw1) == 0;
}

// Full-width 64x64 -> 128 product (Section 4.2).
static inline U128 mul_128_64x64(int64_t x, int64_t y) {
    return u128_unpack((unsigned __int128)(uint64_t)x * (uint64_t)y);
}

// |x - y| and whether the operands were swapped (y > x); branch-free
// conditional negate via the borrow mask (D14).
static inline Diff128Swap subAbs_d128swap_128x128(int64_t xDw0, int64_t xDw1,
                                                  int64_t yDw0, int64_t yDw1) {
    unsigned __int128 x = u128_pack(xDw0, xDw1);
    unsigned __int128 y = u128_pack(yDw0, yDw1);
    unsigned __int128 diff = x - y;
    bool swap = x < y;
    unsigned __int128 mask = swap ? ~(unsigned __int128)0 : 0;
    unsigned __int128 r = (diff ^ mask) - mask;
    U128 u = u128_unpack(r);
    Diff128Swap d = {.diffDw0 = u.dw0, .diffDw1 = u.dw1, .swap = swap};
    return d;
}

#endif

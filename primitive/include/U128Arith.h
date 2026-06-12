// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U128ARITH_H
#define DECIMAL128C_PRIMITIVE_U128ARITH_H

#include <stdbool.h>
#include <stdint.h>

#include "Diff128Swap.h"
#include "U128.h"
#include "Verify.h"

// The U128 core vocabulary (PrimitiveLayer.md Section 5, D5): the operations
// through which core expresses all 128-bit arithmetic. Limb forms (D24); the
// arithmetic ops are WRAPPING (native __int128 +/-/* wrap mod 2^128). All
// header-only `static inline`, mirroring Swift's @inlinable U128Arith.swift
// (the type itself lives in U128.h).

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

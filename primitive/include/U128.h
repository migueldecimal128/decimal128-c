// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U128_H
#define DECIMAL128C_PRIMITIVE_U128_H

#include <stdint.h>

// U128 - a pure 128-bit arithmetic magnitude (XPlatformCoreArchitecture
// Section 4.2). A struct of two signed int64_t dwords, dw0 least significant
// (D23). The dword field list is the uniform cross-platform surface; C reaches
// 128-bit arithmetic through the native unsigned __int128 extension (§8.2).
// The arithmetic vocabulary over this type lives in U128Arith.h, mirroring the
// Swift/Java/Kotlin U128 / U128Arith split.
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

#endif

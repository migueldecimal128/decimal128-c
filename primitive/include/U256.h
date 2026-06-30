// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256_H
#define DECIMAL128C_PRIMITIVE_U256_H

#include <stdint.h>

#include "U128.h" // u128_pack, DECIMAL128_NATIVE_UINT128

// U256 - a pure 256-bit arithmetic magnitude (XPlatformCoreArchitecture
// Section 4.2). A struct of four signed int64_t dwords, dw0 least significant
// (D23/D28). The native backend works on the two 128-bit halves (lo = dw0,dw1;
// hi = dw2,dw3) via `unsigned __int128` (§8.2); the synth backend works on the
// four dwords directly.
typedef struct {
    int64_t dw0;
    int64_t dw1;
    int64_t dw2;
    int64_t dw3;
} U256;

#if defined(__SIZEOF_INT128__)
// Build a U256 from its two native 128-bit halves. Defined whenever the compiler
// has __int128 (the native backend's convenience); the synth backend builds the
// U256 from dwords directly.
static inline U256 u256_from_halves(unsigned __int128 lo, unsigned __int128 hi) {
    U256 r = {
        .dw0 = (int64_t)(uint64_t)lo,
        .dw1 = (int64_t)(uint64_t)(lo >> 64),
        .dw2 = (int64_t)(uint64_t)hi,
        .dw3 = (int64_t)(uint64_t)(hi >> 64)};
    return r;
}
#endif

// -1/0/+1 unsigned 256-bit compare over the two 128-bit halves (hi first).
// Swift Core reaches this through the native U256 `<`/`==`; the limb form is
// the seam the C/JVM cores need (the cross-language uniform surface).
static inline int cmp_int_256x256(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                  int64_t yDw0, int64_t yDw1, int64_t yDw2, int64_t yDw3) {
#if DECIMAL128_NATIVE_UINT128
    unsigned __int128 xHi = u128_pack(xDw2, xDw3);
    unsigned __int128 yHi = u128_pack(yDw2, yDw3);
    if (xHi != yHi) {
        return (xHi < yHi) ? -1 : 1;
    }
    unsigned __int128 xLo = u128_pack(xDw0, xDw1);
    unsigned __int128 yLo = u128_pack(yDw0, yDw1);
    return (xLo < yLo) ? -1 : (xLo == yLo) ? 0 : 1;
#else
    uint64_t xh1 = (uint64_t)xDw3, yh1 = (uint64_t)yDw3;
    if (xh1 != yh1) {
        return (xh1 < yh1) ? -1 : 1;
    }
    uint64_t xh0 = (uint64_t)xDw2, yh0 = (uint64_t)yDw2;
    if (xh0 != yh0) {
        return (xh0 < yh0) ? -1 : 1;
    }
    uint64_t xl1 = (uint64_t)xDw1, yl1 = (uint64_t)yDw1;
    if (xl1 != yl1) {
        return (xl1 < yl1) ? -1 : 1;
    }
    uint64_t xl0 = (uint64_t)xDw0, yl0 = (uint64_t)yDw0;
    return (xl0 < yl0) ? -1 : (xl0 == yl0) ? 0 : 1;
#endif
}

#endif

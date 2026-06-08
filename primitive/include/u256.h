// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U256_H
#define DECIMAL128C_PRIMITIVE_U256_H

#include <stdint.h>

#include "u128.h" // u128_pack

// U256 - a pure 256-bit arithmetic magnitude (XPlatformCoreArchitecture
// Section 4.2). A struct of four signed int64_t dwords, dw0 least significant
// (D23/D28). C and Swift work on the two 128-bit halves (lo = dw0,dw1;
// hi = dw2,dw3) via the native unsigned __int128 extension (§8.2).
typedef struct {
    int64_t dw0;
    int64_t dw1;
    int64_t dw2;
    int64_t dw3;
} U256;

// Build a U256 from its two 128-bit halves.
static inline U256 u256_from_halves(unsigned __int128 lo, unsigned __int128 hi) {
    U256 r = {
        .dw0 = (int64_t)(uint64_t)lo,
        .dw1 = (int64_t)(uint64_t)(lo >> 64),
        .dw2 = (int64_t)(uint64_t)hi,
        .dw3 = (int64_t)(uint64_t)(hi >> 64)};
    return r;
}

#endif

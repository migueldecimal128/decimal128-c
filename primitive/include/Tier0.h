// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_TIER0_H
#define DECIMAL128C_PRIMITIVE_TIER0_H

#include <stdint.h>

#include "Verify.h"

// Tier 0 (PrimitiveLayer.md Section 3.2): the irreducible scalar operations.
// Dwords cross as signed int64_t (D29); the `u` op prefix marks the unsigned
// semantics, reached by casting to uint64_t inside the body. Per Section 8.2,
// C's tier 0 is native -- these are always-inline wrappers over native
// operations and the unsigned __int128 extension, so they compile to nothing
// but the underlying instruction.

// High 64 bits of the unsigned 64x64 product.
static inline int64_t umulHi_64_64x64(int64_t a, int64_t b) {
    return (int64_t)(((unsigned __int128)(uint64_t)a * (uint64_t)b) >> 64);
}

// Unsigned 64/64 quotient.
static inline int64_t udiv_64_64x64(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a / (uint64_t)b);
}

// Unsigned 64/64 remainder.
static inline int64_t urem_64_64x64(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a % (uint64_t)b);
}

// -1/0/+1 unsigned compare.
static inline int ucmp_int_64x64(int64_t a, int64_t b) {
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    return (ua < ub) ? -1 : (ua == ub) ? 0 : 1;
}

// Leading zero count; clz_int_64(0) == 64. __builtin_clzll(0) is undefined, so
// the zero case is guarded explicitly (a C-only concern -- Section 8.2).
static inline int clz_int_64(int64_t a) {
    return (a == 0) ? 64 : __builtin_clzll((unsigned long long)(uint64_t)a);
}

// Logical right shift; n in 0..<64.
static inline int64_t ushr_64_64(int64_t a, int n) {
    verify("", n >= 0 && n < 64);
    return (int64_t)((uint64_t)a >> n);
}

// High 32 bits of a dword, zero-extended.
static inline int64_t hi32_64(int64_t dw) {
    return (int64_t)((uint64_t)dw >> 32);
}

// Low 32 bits of a dword, zero-extended.
static inline int64_t lo32_64(int64_t dw) {
    return (int64_t)((uint64_t)dw & 0xFFFFFFFFu);
}

#endif

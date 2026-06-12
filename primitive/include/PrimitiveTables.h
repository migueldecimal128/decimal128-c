// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_PRIMITIVETABLES_H
#define DECIMAL128C_PRIMITIVE_PRIMITIVETABLES_H

#include <stdbool.h>
#include <stdint.h>

#include "U128Arith.h" // cmp_int_128x128 (for the pow10_34 predicates)

// Shared read-only power-of-ten tables (PrimitiveLayer.md Section 4.5, D16),
// defined once in tables.c, directly readable by core.

// Mask applied to a power index before doubling for the flat layout.
#define POW10_BCE 0x3F

// Low 54 bits set -- the 54-bit chunk mask used by the Barrett pow5 kernels
// (Swift Primitive MASK54L). Carried as int64_t (the chunk kernels mask dwords).
#define MASK54L INT64_C(0x003FFFFFFFFFFFFF)

extern const int64_t POW10[128];     // 10^0..10^38 as (lo, hi) pairs; 39..63 zero
extern const int64_t POW10_256[156]; // 10^39..10^77 as (dw0..dw3) quads

// Dword read surface (core-facing): transliterates Swift's POW10.dw[(p<<1)]
// indexing. The lo/hi limbs of 10^p live at POW10[(p&POW10_BCE)<<1 | {0,1}];
// a U256 entry's four limbs at POW10_256[i<<2 | {0,1,2,3}]. Core reads only
// this dword surface; Primitive composes whole values from these accessors.
static inline int64_t pow10Dw0(int p) { return POW10[(p & POW10_BCE) << 1]; }
static inline int64_t pow10Dw1(int p) { return POW10[((p & POW10_BCE) << 1) | 1]; }

static inline int64_t pow10_256Dw0(int i) { return POW10_256[i << 2]; }
static inline int64_t pow10_256Dw1(int i) { return POW10_256[(i << 2) | 1]; }
static inline int64_t pow10_256Dw2(int i) { return POW10_256[(i << 2) | 2]; }
static inline int64_t pow10_256Dw3(int i) { return POW10_256[(i << 2) | 3]; }

// Whole-value 10^p as a U128 (composed from the dword accessors). Mirrors the
// Java/Kotlin pow10U128; used to build the POW10_34/_38 verify bounds.
static inline U128 pow10U128(int p) { return fromLoHi_128_64x64(pow10Dw0(p), pow10Dw1(p)); }

// The canonical-coefficient bound predicates over 10^34, the seam form of
// Core's `coeff < POW10_34` / `coeff >= POW10_34` (native 128-bit operators on
// Swift). Naming follows isZero_bool_128. The _38 pair is deferred until D38
// needs it (matches the Swift/Java/Kotlin ports).
static inline bool isLt_pow10_34_bool_128(int64_t dw0, int64_t dw1) {
    return cmp_int_128x128(dw0, dw1, pow10Dw0(34), pow10Dw1(34)) < 0;
}

static inline bool isGe_pow10_34_bool_128(int64_t dw0, int64_t dw1) {
    return cmp_int_128x128(dw0, dw1, pow10Dw0(34), pow10Dw1(34)) >= 0;
}

// 5^0..5^13 and the Barrett reciprocals mu[i] = floor(2^64 / 5^i) (D20).
extern const int64_t POW5_64[14];
extern const int64_t BARRETT_POW5_MU[14];

// The range-reciprocal (rrmp10) tables live in Rrmp10Tables.h (matching the
// Swift/Java/Kotlin Rrmp10Tables split).

#endif

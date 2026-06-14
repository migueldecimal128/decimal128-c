// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_PRIMITIVETABLES_H
#define DECIMAL128C_PRIMITIVE_PRIMITIVETABLES_H

#include <stdbool.h>
#include <stdint.h>

#include "U128Arith.h" // cmp_int_128x128 (for the pow10_34 predicates)
#include "Verify.h"    // verify (pow10_128_dw0/dw1 domain guard)

// Shared read-only power-of-ten table (PrimitiveLayer.md Section 4.5, D16),
// defined once in tables.c, directly readable by core. A single flat
// int64_t limb array (lo first) laid out in two stride regions, concatenated:
//   * 10^0 .. 10^38 as U128 (lo, hi) pairs   -> offset (p << 1),            0..77
//   * 10^39 .. 10^77 as U256 (dw0..dw3) quads -> offset 78 + ((p-39) << 2), 78..233
// 22 longs of tail padding round the store up to 256 so a single `& 0xFF`
// (POW10_BCE) on any limb index proves it in-bounds -- one mask eliminates the
// bounds check for both regions and every limb (BCE). Core reads only the
// dword surface below; Primitive composes whole values from those accessors.

// Whole-table BCE mask: the store is 256 longs, so masking any limb index with
// 0xFF proves 0 <= idx < 256 to the optimizer. Valid indices never exceed 233,
// so the mask is a no-op on every in-contract access.
#define POW10_BCE 0xFF

// Offset (in longs) where the 4-limb (U256) region begins: 39 two-limb pairs.
#define POW10_QUAD_BASE 78

// Offset (in longs) of the POW5_64 region (5^0..5^13) folded into the POW10
// tail: Region B ends at 233, so POW5 occupies 234..247.
#define POW5_64_BASE 234

// Low 54 bits set -- the 54-bit chunk mask used by the Barrett pow5 kernels
// (Swift Primitive MASK54L). Carried as int64_t (the chunk kernels mask dwords).
#define MASK54L INT64_C(0x003FFFFFFFFFFFFF)

extern const int64_t POW10[256]; // Region A: 10^0..10^38 (lo,hi) pairs;
                                 // Region B: 10^39..10^77 (dw0..dw3) quads at +78

// Dword read surface (core-facing): transliterates Swift's POW10.dw[...]
// indexing. The lo/hi limbs of 10^p live at POW10[(p<<1)|{0,1}] (Region A);
// a U256 entry's four limbs at POW10[POW10_QUAD_BASE + (i<<2)|{0..3}] (Region B).
// The final index is masked with POW10_BCE so the read is provably in-bounds
// (BCE); for in-contract p the mask is a no-op. Core reads only this dword
// surface; Primitive composes whole values from these accessors.
static inline int64_t pow10_128_dw0(int p) { verify("", p <= 38); return POW10[(p << 1) & POW10_BCE]; }
static inline int64_t pow10_128_dw1(int p) { verify("", p <= 38); return POW10[((p << 1) | 1) & POW10_BCE]; }

static inline int64_t pow10_256_dw0(int i) { return POW10[(POW10_QUAD_BASE + (i << 2)) & POW10_BCE]; }
static inline int64_t pow10_256_dw1(int i) { return POW10[(POW10_QUAD_BASE + (i << 2) + 1) & POW10_BCE]; }
static inline int64_t pow10_256_dw2(int i) { return POW10[(POW10_QUAD_BASE + (i << 2) + 2) & POW10_BCE]; }
static inline int64_t pow10_256_dw3(int i) { return POW10[(POW10_QUAD_BASE + (i << 2) + 3) & POW10_BCE]; }

// Whole-value 10^p as a U128 (composed from the dword accessors). Mirrors the
// Java/Kotlin pow10U128; used to build the POW10_34/_38 verify bounds.
static inline U128 pow10U128(int p) { return fromLoHi_128_64x64(pow10_128_dw0(p), pow10_128_dw1(p)); }

// The canonical-coefficient bound predicates over 10^34, the seam form of
// Core's `coeff < POW10_34` / `coeff >= POW10_34` (native 128-bit operators on
// Swift). Naming follows isZero_bool_128. No fixed _38 pair was added: the
// general cmp_int_128x128_pow10 (below) serves the 10^38 and variable-power
// compares (D40).
static inline bool isLt_pow10_34_bool_128(int64_t dw0, int64_t dw1) {
    return cmp_int_128x128(dw0, dw1, pow10_128_dw0(34), pow10_128_dw1(34)) < 0;
}

static inline bool isGe_pow10_34_bool_128(int64_t dw0, int64_t dw1) {
    return cmp_int_128x128(dw0, dw1, pow10_128_dw0(34), pow10_128_dw1(34)) >= 0;
}

// Core's `cmp(coeff, 10^p)` against the POW10 table, with both dword lookups
// folded into the Primitive layer so Core carries no table reads. Returns the
// cmp_int_128x128 sign code (<0 / 0 / >0); Core applies the relational test.
static inline int cmp_int_128x128_pow10(int64_t dw0, int64_t dw1, int p) {
    return cmp_int_128x128(dw0, dw1, pow10_128_dw0(p), pow10_128_dw1(p));
}

// POW5_64 region -- 5^p (p <= 13) as a single int64_t limb at flat offset
// POW5_64_BASE + p, folded into the POW10 tail so the read shares the `& 0xFF`
// BCE mask. Returns int64_t (5^13 < 2^31, so the sign bit is always clear).
static inline int64_t pow5_64(int p) { verify("", p <= 13); return POW10[(POW5_64_BASE + p) & POW10_BCE]; }

// Barrett reciprocals mu[i] = floor(2^64 / 5^i) (D20).
extern const int64_t BARRETT_POW5_MU[14];

// The range-reciprocal (rrmp10) tables live in Rrmp10Tables.h (matching the
// Swift/Java/Kotlin Rrmp10Tables split).

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_TABLES_H
#define DECIMAL128C_PRIMITIVE_TABLES_H

#include <stdint.h>

// Shared read-only power-of-ten tables (PrimitiveLayer.md Section 4.5, D16),
// defined once in tables.c, directly readable by core.

// Mask applied to a power index before doubling for the flat layout.
#define POW10_BCE 0x3F

extern const int64_t POW10[128];     // 10^0..10^38 as (lo, hi) pairs; 39..63 zero
extern const int64_t POW10_256[156]; // 10^39..10^77 as (dw0..dw3) quads

// 5^0..5^13 and the Barrett reciprocals mu[i] = floor(2^64 / 5^i) (D20).
extern const int64_t POW5_64[14];
extern const int64_t BARRETT_POW5_MU[14];

// Range-reciprocal (rrmp10) tables (D16): packed descriptors + multiplier
// limbs, read as uint64; byte-packed digitLen->pIndex lookups read via the
// Int accessors in rrmp10.h.
extern const int64_t RRMP10_PARAMS[242];
extern const uint8_t RRMP10_LOOKUP_128[171];
extern const uint8_t RRMP10_LOOKUP_256_34[24];
extern const uint8_t RRMP10_LOOKUP_256_38[20];

#endif

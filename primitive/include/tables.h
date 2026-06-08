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

#endif

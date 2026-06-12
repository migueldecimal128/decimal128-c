// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_RRMP10KERNEL_H
#define DECIMAL128C_PRIMITIVE_RRMP10KERNEL_H

#include <stdint.h>

#include "Quot128Residue.h"

// The rrmp10 kernel unit (PrimitiveLayer.md D16): range-reciprocal division by
// powers of 10 -- multiply by a precomputed variable-length multiplier and
// shift. The two entry points return Quot128Residue directly (D17): the
// quotient fits 128 bits by table construction, and the discarded digits are
// categorized into the 2-bit residue. Everything below the entries is
// platform-local decomposition; C pipelines the partial products through an
// unsigned __int128 carry-save accumulator (the native analog of Swift's
// UInt128 body). Strategy -- the digitLen range demands and digitLen->pIndex
// choice -- stays in core, which consults the byte-packed lookups through the
// Int-returning accessors below (the D16 refinement of D4's direct-read rule).

// Divides a 128-bit dividend (dw1 nonzero) by 10^pow10 via the multiplier at
// pIndex in RRMP10_PARAMS.
Quot128Residue divPow10_q128res_128_rrmp10(int64_t xDw0, int64_t xDw1, int pIndex, int pow10);

// Divides a 256-bit dividend (dw2 nonzero) by 10^pow10 via the multiplier at
// pIndex in RRMP10_PARAMS.
Quot128Residue divPow10_q128res_256_rrmp10(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                           int pIndex, int pow10);

// Int-returning accessors for the byte-packed digitLen->pIndex lookups (D16).
int rrmp10Lookup128(int i);
int rrmp10Lookup256_34(int i);
int rrmp10Lookup256_38(int i);

#endif

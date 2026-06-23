// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIVPOW10RECIPMUL256_H
#define DECIMAL128C_PRIMITIVE_DIVPOW10RECIPMUL256_H

#include <stdint.h>

#include "Quot128Residue.h"

// Single reciprocal-multiply kernel for x / 10^pow10 (256-bit dividend,
// coefficient > 128 bits), pow10 1..77, returning the 128-bit quotient +
// classified residue. One 256x256->512 multiply plus a shift, uniform across
// the whole range -- D45's 128-bit recipmul one tier up (PrimitiveLayer.md
// D47). Backs the Core div_256_pow10_q128res dispatch for the hi != 0 case.
Quot128Residue divPow10_q128res_256_recipmul(int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3,
                                             int pow10);

#endif

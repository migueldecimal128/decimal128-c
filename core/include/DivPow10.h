// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_DIVPOW10_H
#define DECIMAL128C_CORE_DIVPOW10_H

#include "Quot128Residue.h"
#include "Quot256Residue.h"
#include "U128.h"
#include "U256.h"

// Core dispatch over the divPow10 strategies (magic / Barrett / direct /
// RRMP10), selected by pow10 and dividend digit length. Returns the 128-bit
// quotient and the residue of the digits shifted out to the right.

// Requires 1 <= pow10 < digitLen(x).
Quot128Residue div_128_pow10_q128res(U128 x, int pow10);

// Tolerant entry point: pow10 in 0..13000, any relation to digitLen.
Quot128Residue div_128_pow10_checked_q128res(U128 x, int pow10);

// 256-bit dispatch (serves wide arithmetic products via finalize_256).
Quot256Residue div_256_pow10_q256res(U256 x, int pow10);
Quot128Residue div_256_pow10_q128res(U256 x, int pow10);
Quot256Residue div_256_pow10_checked_q256res(U256 x, int pow10);

#endif

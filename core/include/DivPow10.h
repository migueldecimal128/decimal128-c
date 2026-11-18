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

// x / 10^pow10 with the residue of the discarded digits. Requires 1 <= pow10 <
// digitLen(x).
Quot128Residue div_128_pow10_q128res(U128 x, int pow10);

// x / 10^pow10 with the residue of the discarded digits. Tolerant entry point:
// pow10 in 0...13000, in any relation to digitLen(x).
Quot128Residue div_128_pow10_checked_q128res(U128 x, int pow10);

// currently only used by AddWide
Quot256Residue div_256_pow10_q256res(U256 x, int pow10);
Quot128Residue div_256_pow10_q128res(U256 x, int pow10);
Quot256Residue div_256_pow10_checked_q256res(U256 x, int pow10);

#endif

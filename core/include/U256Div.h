// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_U256DIV_H
#define DECIMAL128C_CORE_U256DIV_H

#include "Quot128Rem128.h"
#include "Quot128Residue.h"
#include "Quot256Rem128.h"
#include "Quot256Rem256.h"
#include "U128.h"
#include "U256.h"

// 256-bit division dispatch: fast paths for narrow divisors / narrow dividends,
// otherwise Knuth Algorithm D (DivKnuth).

// x / y, x % y (256-bit quotient, 128-bit divisor).
Quot256Rem128 u256DivRem128(U256 x, U128 y);

// As u256DivRem128, asserting the quotient fits in 128 bits.
Quot128Rem128 u256DivRem_128(U256 x, U128 y);

// x / y, x % y (256-bit quotient and remainder).
Quot256Rem256 u256DivRem256(U256 x, U256 y);

// x / y with the discarded remainder's residue (128-bit divisor; quotient fits
// in 128 bits). The divider behind D128 divide.
Quot128Residue u256DivResidue_128(U256 x, U128 y);

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_DIVKNUTH_H
#define DECIMAL128C_CORE_DIVKNUTH_H

#include "Quot256Rem128.h"
#include "Quot256Rem256.h"
#include "Quot256Rem64.h"
#include "U128.h"
#include "U256.h"

// Knuth Algorithm D division in base 2^32, over a fixed 32 x int64 stack
// scratch (each slot a zero-extended 32-bit limb; no heap). The wrappers
// specialize the divisor width.

// x / y, x % y for a full 256-bit divisor. Preconditions: y > 1, x > y.
Quot256Rem256 div_256_256_q256r256_knuth(U256 x, U256 y);

// Specialized for a 64-bit divisor whose top 32 bits are nonzero.
Quot256Rem64 div_256_64_q256r64_knuth(U256 x, int64_t y0);

// Specialized for a 128-bit divisor whose top 64 bits are nonzero.
Quot256Rem128 div_256_128_q256r128_knuth(U256 x, U128 y0);

#endif

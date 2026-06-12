// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_DIVDIRECT_H
#define DECIMAL128C_CORE_DIVDIRECT_H

#include "Quot128Residue.h"
#include "U128.h"

// Direct divide-by-10^pow10 (full long division), returning the 128-bit
// quotient and the residue of the discarded remainder.
Quot128Residue div_128_pow10_q128res_direct(U128 x, int pow10);

// NOTE (Phase D): div_256_pow10_q128res_direct is deferred -- it serves the
// 256-bit divPow10 path used by wide arithmetic.

#endif

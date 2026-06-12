// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_DIVRANGERECIPMULPOW10_H
#define DECIMAL128C_CORE_DIVRANGERECIPMULPOW10_H

#include "Quot128Residue.h"
#include "U128.h"

// Range Recip Mul Pow10 (RRMP10): divide by powers of 10 via reciprocal
// multiply with parameters precalculated per (dividend.digitLen, pow10) range.
// This is the CORE side of the D16 split (digitLen range demands + the
// digitLen->pIndex lookup); the kernels and tables live in the primitive layer
// (Rrmp10Kernel / Rrmp10Tables).

// digitLen must be in 21..38, pow10 in 20..37.
Quot128Residue div_128_pow10_q128res_rrmp10(U128 x, int pow10);

// NOTE (Phase D): the 256-bit RRMP10 entry points (div_256_pow10_q128res_rrmp10,
// div_256_pow10_q256res_rrmp10) are deferred -- they serve wide arithmetic.

#endif

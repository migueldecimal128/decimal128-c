// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIVPOW10RECIPMUL128_H
#define DECIMAL128C_PRIMITIVE_DIVPOW10RECIPMUL128_H

#include <stdint.h>

#include "Quot128Residue.h"

// Single reciprocal-multiply kernel for x / 10^pow10 (128-bit dividend), pow10
// 1..38, returning the quotient and the classified residue. One 128*128->256
// multiply plus a shift, uniform across the whole range. Backs Core's divPow10
// dispatch for pow10 >= 2 (pow10 == 1 keeps the divide-by-10 magic).
Quot128Residue divPow10_q128res_128_recipmul(int64_t xDw0, int64_t xDw1, int pow10);

#endif

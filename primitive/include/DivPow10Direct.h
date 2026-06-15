// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIVPOW10DIRECT_H
#define DECIMAL128C_PRIMITIVE_DIVPOW10DIRECT_H

#include <stdint.h>

#include "Quot128Residue.h"

// Direct division by 10^pow10 via the general 128/128 divRem primitive (no
// Barrett / reciprocal machinery), classifying the discarded residue in place
// (D42). Backs the Core divPow10 dispatch for the mid-range pow10 cases the
// Barrett / RRMP10 paths do not cover.

// x / 10^pow10 (128-bit dividend): quotient + classified residue.
Quot128Residue divPow10_q128res_128_direct(int64_t xDw0, int64_t xDw1, int pow10);

#endif

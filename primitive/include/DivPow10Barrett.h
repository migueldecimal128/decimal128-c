// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIVPOW10BARRETT_H
#define DECIMAL128C_PRIMITIVE_DIVPOW10BARRETT_H

#include <stdint.h>

#include "Quot128Rem64.h"
#include "Quot128Residue.h"
#include "Quot256Rem64.h"
#include "Quot256Residue.h"

// The 128-bit exact-remainder Barrett pow10 unit (D20). Divides a U128 by
// 10^k (k in 1..BARRETT_POW10_MAX) returning the full quotient and exact
// 64-bit remainder. 10^k = 2^k * 5^k: the 2^k part is a shift, the 5^k part is
// Barrett reduction over the tabulated reciprocals (BARRETT_POW5_MU).
#define BARRETT_POW10_MAX 13

Quot128Rem64 divPow10_q128r64_128_barrett(int64_t xDw0, int64_t xDw1, int pow10);

// x / 10^pow10 (256-bit dividend) with the exact 64-bit remainder.
Quot256Rem64 divPow10_q256r64_256_barrett(
        int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int pow10);

// Residue-classifying entries (D42): divide and classify the discarded
// remainder in one call, returning Quot*Residue directly (the rrmp10 shape,
// D17). These are what the Core divPow10 dispatch calls; the Rem-returning
// entries above remain for the chunk loop and any exact-remainder need.

// x / 10^pow10 (128-bit dividend): quotient + classified residue.
Quot128Residue divPow10_q128res_128_barrett(int64_t xDw0, int64_t xDw1, int pow10);

// x / 10^pow10 (256-bit dividend, quotient demanded to fit U128): quotient +
// classified residue.
Quot128Residue divPow10_q128res_256_barrett(
        int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int pow10);

// x / 10^pow10 (256-bit dividend): 256-bit quotient + classified residue.
Quot256Residue divPow10_q256res_256_barrett(
        int64_t xDw0, int64_t xDw1, int64_t xDw2, int64_t xDw3, int pow10);

#endif

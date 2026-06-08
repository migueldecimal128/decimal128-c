// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIVPOW10BARRETT_H
#define DECIMAL128C_PRIMITIVE_DIVPOW10BARRETT_H

#include <stdint.h>

#include "quot128rem64.h"

// The 128-bit exact-remainder Barrett pow10 unit (D20). Divides a U128 by
// 10^k (k in 1..BARRETT_POW10_MAX) returning the full quotient and exact
// 64-bit remainder. 10^k = 2^k * 5^k: the 2^k part is a shift, the 5^k part is
// Barrett reduction over the tabulated reciprocals (BARRETT_POW5_MU).
#define BARRETT_POW10_MAX 13

Quot128Rem64 divPow10_q128r64_128_barrett(int64_t xDw0, int64_t xDw1, int pow10);

// 32-bit chunk Barrett kernel, shared with core's 256-bit Barrett side.
Quot128Rem64 barrett_128_32_mu_q128r64(int64_t xDw0, int64_t xDw1, int64_t denom, int64_t mu);

#endif

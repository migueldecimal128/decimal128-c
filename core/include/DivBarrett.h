// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_DIVBARRETT_H
#define DECIMAL128C_CORE_DIVBARRETT_H

#include "Quot128Residue.h"
#include "U128.h"

// Divide x by 10^pow10 (1 <= pow10 <= BARRETT_POW10_MAX) via the primitive
// Barrett step, returning the 128-bit quotient and the discarded residue.
Quot128Residue div_128_pow10_q128res_barrett(U128 x, int pow10);

// NOTE (Phase D): the 256-bit Barrett dispatch and chunk kernels
// (div_256_pow10_q256r64_barrett, div_256_pow10_q128res_barrett[_loop],
// div_256_pow10_q256res_barrett, div_128_pow10_q128res_barrett_loop) are
// deferred -- they serve the 256-bit divPow10 path used by wide arithmetic.

#endif

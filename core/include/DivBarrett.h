// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_DIVBARRETT_H
#define DECIMAL128C_CORE_DIVBARRETT_H

#include "Quot128Residue.h"
#include "Quot256Rem64.h"
#include "Quot256Residue.h"
#include "U128.h"
#include "U256.h"

// Divide x by 10^pow10 (1 <= pow10 <= BARRETT_POW10_MAX) via the primitive
// Barrett step, returning the 128-bit quotient and the discarded residue.
Quot128Residue div_128_pow10_q128res_barrett(U128 x, int pow10);

// 256-bit Barrett: 10^k = 2^k * 5^k -> shift then Barrett over 5^k.
Quot256Rem64 div_256_pow10_q256r64_barrett(U256 x, int pow10);
Quot256Residue div_256_pow10_q256res_barrett(U256 x, int pow10);
Quot128Residue div_256_pow10_q128res_barrett(U256 x, int pow10);

// Chunked Barrett loops (pow10 up to 77), accumulating residue.
Quot128Residue div_128_pow10_q128res_barrett_loop(U128 x, int pow10);
Quot128Residue div_256_pow10_q128res_barrett_loop(U256 x, int pow10);

#endif

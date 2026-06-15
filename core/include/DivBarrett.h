// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_DIVBARRETT_H
#define DECIMAL128C_CORE_DIVBARRETT_H

#include "Quot128Residue.h"
#include "U256.h"

// Chunked Barrett loop (pow10 up to 77), accumulating residue. The single-step
// divide-and-classify kernels live in the primitive DivPow10Barrett unit
// (D41/D42); this loop is strategy (D16) and stays Core.
Quot128Residue div_256_pow10_q128res_barrett_loop(U256 x, int pow10);

#endif

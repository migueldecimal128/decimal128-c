// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D38FINALIZE_H
#define DECIMAL128C_CORE_D38FINALIZE_H

#include "D38.h"
#include "Residue.h"
#include "U128.h"
#include "U256.h"

// Round a (sign, qExp, coefficient, residue) into a 38-digit D38 (round-half-
// even). The D38 equivalent of finalize_128/256.
D38 d38_finalize_128(bool sign, int qExp, U128 u128, Residue residue);
D38 d38_finalize_256(bool sign, int qExp, U256 u256, Residue residue);

#endif

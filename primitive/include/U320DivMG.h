// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U320DIVMG_H
#define DECIMAL128C_PRIMITIVE_U320DIVMG_H

#include "Quot320Rem160.h"
#include "U320.h"

// x / y and x mod y for a nonzero y < 2^160 (as a U192) and any x < 2^320: the
// D48 divide and isqrt (D48CWorkOrder.md Phase 1; Swift U320DivMG.swift).
Quot320Rem160 divRem_320_160_mg(U320 x, U192 y);

#endif

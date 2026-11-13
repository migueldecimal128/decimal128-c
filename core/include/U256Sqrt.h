// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_U256SQRT_H
#define DECIMAL128C_CORE_U256SQRT_H

#include "Residue.h"
#include "U128.h"
#include "U256.h"

// Exact integer floor square root over U256, shared by D128 squareRoot. Scales
// the coefficient to a 75-76 digit integer R whose exact floor root is 38
// digits, then derives the round residue from the exact remainder.
typedef struct {
    int resultQExp;
    U256 s;
    Residue residue;
} SqrtFloor;

SqrtFloor sqrtFloorScaled(U128 coeff, int qExp, int digitLen);

// Exact integer floor square root: the unique s with s^2 <= R < (s+1)^2.
U256 isqrtFloor(U256 r);

#endif

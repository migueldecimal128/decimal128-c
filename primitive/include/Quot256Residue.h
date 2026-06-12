// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_QUOT256RESIDUE_H
#define DECIMAL128C_PRIMITIVE_QUOT256RESIDUE_H

#include <stdint.h>

#include "Residue.h"

// Result aggregate for the 256-bit divPow10 family (PrimitiveLayer.md D17):
// a 256-bit quotient magnitude paired with the Residue categorizing the
// digits shifted out to the right. Residue is a 2-bit Int, so every field is
// a regime scalar. Returned by value (XPlatformCoreArchitecture §5).
// Constructed in Core (DivBarrett, DivRangeRecipMulPow10, DivPow10, U256Div).
typedef struct {
    int64_t quotDw0;
    int64_t quotDw1;
    int64_t quotDw2;
    int64_t quotDw3;
    Residue residue;
} Quot256Residue;

#endif

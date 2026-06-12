// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_QUOT128RESIDUE_H
#define DECIMAL128C_PRIMITIVE_QUOT128RESIDUE_H

#include <stdint.h>

#include "Residue.h"

// Result aggregate for the divPow10 q128res family (PrimitiveLayer.md D17):
// a 128-bit quotient magnitude paired with the Residue categorizing the
// digits shifted out to the right. Residue is a 2-bit Int, so every field is
// a regime scalar. Returned by value (XPlatformCoreArchitecture §5).
typedef struct {
    int64_t quotDw0;
    int64_t quotDw1;
    Residue residue;
} Quot128Residue;

#endif

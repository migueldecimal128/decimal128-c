// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_QUOT320RESIDUE_H
#define DECIMAL128C_PRIMITIVE_QUOT320RESIDUE_H

#include <stdint.h>

#include "Compiler.h" // PRIM_ALWAYS_INLINE
#include "Residue.h"
#include "U320.h"

// Result aggregate for the D48 divPow10 family (divPow10_q320res_*): a 320-bit
// quotient with the Residue of the discarded digits. Dword fields, role-major,
// ascending (D23), as Swift's Quot320Residue. Returned by value.
typedef struct {
    int64_t quotDw0;
    int64_t quotDw1;
    int64_t quotDw2;
    int64_t quotDw3;
    int64_t quotDw4;
    Residue residue;
} Quot320Residue;

PRIM_ALWAYS_INLINE Quot320Residue quot320Residue_make(U320 quot, Residue residue) {
    Quot320Residue r = {.quotDw0 = quot.dw0, .quotDw1 = quot.dw1, .quotDw2 = quot.dw2,
                        .quotDw3 = quot.dw3, .quotDw4 = quot.dw4, .residue = residue};
    return r;
}

// The quotient as a U320 (Swift: .quot).
PRIM_ALWAYS_INLINE U320 quot320Residue_quot(Quot320Residue q) {
    U320 r = {.dw0 = q.quotDw0, .dw1 = q.quotDw1, .dw2 = q.quotDw2, .dw3 = q.quotDw3, .dw4 = q.quotDw4};
    return r;
}

#endif

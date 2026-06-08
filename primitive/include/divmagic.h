// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_DIVMAGIC_H
#define DECIMAL128C_PRIMITIVE_DIVMAGIC_H

#include <stdint.h>

#include "quot128residue.h"

// Divide by 10 via a fixed-reciprocal multiply (D19): the barrettStep pattern
// with a hardcoded constant. Returns the quotient and the residue categorizing
// the single discarded digit.
Quot128Residue div1e1_q128res_128_magic(int64_t xDw0, int64_t xDw1);

#endif

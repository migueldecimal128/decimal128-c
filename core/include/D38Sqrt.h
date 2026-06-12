// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D38SQRT_H
#define DECIMAL128C_CORE_D38SQRT_H

#include "D38.h"

// Correctly-rounded square root in the 38-digit D38 domain (round-half-even, no
// preferred-exponent reduction), used by the ln/log10 Pade argument reduction.
D38 d38_sqrt(D38 x);

#endif

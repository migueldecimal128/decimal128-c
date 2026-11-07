// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128EXPCONSTANTS_H
#define DECIMAL128C_CORE_D128EXPCONSTANTS_H

#include "D38.h"
#include "U256.h"

// D38 Pade constants for the exp / exp10 kernels. Compile-time literals.

#define PADE_EXP_COUNT 10

extern const D38 D38_EIGHT;
// ln(10) to 50 digits as a U256 coefficient x 10^-49 (the exp range reduction
// cancels ~5 leading digits, so a 38-digit ln10 would lose precision).
extern const U256 U256_LN10_50_COEFF;
#define LN10_50_QEXP (-49)

extern const D38 padeExpPWeights[PADE_EXP_COUNT];
extern const D38 padeExpQWeights[PADE_EXP_COUNT];     // Q(z) = P(-z)
extern const D38 padeExp10PWeights[PADE_EXP_COUNT];
extern const D38 padeExp10QWeights[PADE_EXP_COUNT];

#endif

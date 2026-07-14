// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D38FMA_H
#define DECIMAL128C_CORE_D38FMA_H

#include "D38.h"
#include "U256.h"

// round38(x*y + c) with a single round-half-even (the Pade Horner step).
D38 d38_fma(D38 x, D38 y, D38 c);

// Add two wide signed values (sign, qExp, <=77-digit U256 coeff) and round to a
// 38-digit D38. Shared by fma and the exp range reduction (x - n*ln10).
D38 d38_addWide(bool prodSign, int prodQ, U256 prodCoeff, bool cSign, int cQ, U256 cCoeff);

#endif

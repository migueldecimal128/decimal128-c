// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128LOGCONSTANTS_H
#define DECIMAL128C_CORE_D128LOGCONSTANTS_H

#include "D38.h"

// D38 Pade constants for the ln / log10 kernels. Compile-time literals (the
// D38 limbs are generated from the 38-digit decimal strings by gen_pade.c).

#define PADE_LN_P_COUNT 9
#define PADE_LOG_Q_COUNT 10

extern const D38 D38_ONE;
extern const D38 D38_Z_THRESHOLD;  // sqrt-reduction stop threshold (|c'-1| < 0.02)
extern const D38 D38_LN10;         // ln(10), 38 digits
extern const D38 padeLnPWeights[PADE_LN_P_COUNT];
extern const D38 padeLog10PWeights[PADE_LN_P_COUNT];
extern const D38 padeLogQWeights[PADE_LOG_Q_COUNT];
extern const D38 D38_LN_TABLE[10];    // ln(k), k in [1,9]; 0,1 zero
extern const D38 D38_LOG10_TABLE[10]; // log10(k), k in [1,9]; 0,1 zero

#endif

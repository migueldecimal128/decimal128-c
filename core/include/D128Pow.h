// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128POW_H
#define DECIMAL128C_CORE_D128POW_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 §9.2 pow(x, y): x raised to a decimal power. Integer exponents
// delegate to d128_pown; the finite-nonzero transcendental core computes
// x^y = exp10(y * log10(x)) in the 48-digit D48 intermediate with one final
// round, then applies the GDAS preferred exponent floor(y * Q(x)).
//
// Correctly rounded, except that for arguments very close to 1 (for `exp` and
// `exp10`, very close to 0) the result can be 1 ulp off, almost always in a
// directed rounding mode (CrossPlatformArchitecture.md, "Transcendental
// accuracy").
D128 d128_pow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
D128 d128_pow_tte(D128 x, D128 y);
D128 d128_pow_rnd(D128 x, D128 y, Round rnd);
D128 d128_pow_ctx(D128 x, D128 y, Context *ctx);

// True iff x is a finite integer (zero included).
bool d128_isExactIntegral(D128 x);

#endif

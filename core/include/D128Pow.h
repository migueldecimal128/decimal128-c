// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128POW_H
#define DECIMAL128C_CORE_D128POW_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 Section 9.2 pow(x, y): x raised to a decimal power. An integer
// y delegates to pown (or, beyond 32 bits, to powHugeIntegerY); the
// finite-nonzero core computes x^y = 10^(y * log10(x)) in D48 with one final
// rounding, then applies the GDAS preferred exponent floor(y * Q(x)).
// Correctly rounded, except within the documented 1-ulp gap
// (CrossPlatformArchitecture.md, "Transcendental accuracy").
D128 d128_pow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
D128 d128_pow_tte(D128 x, D128 y);
D128 d128_pow_rnd(D128 x, D128 y, Round rnd);
D128 d128_pow_ctx(D128 x, D128 y, Context *ctx);

// True iff x is an exact integer (a finite value with no fractional part).
bool d128_isExactIntegral(D128 x);

#endif

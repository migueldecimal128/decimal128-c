// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128LOG_H
#define DECIMAL128C_CORE_D128LOG_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 Section 9.2 log(x), the natural logarithm. The finite nonzero
// magnitude is computed in the 48-digit D48 domain (argument reduction,
// square-root reduction, an [11/12] Pade approximant), then rounded once with
// the caller's rounding. Correctly rounded, except within the documented 1-ulp
// gap (CrossPlatformArchitecture.md, "Transcendental accuracy").
D128 d128_ln_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_ln_tte(D128 x);
D128 d128_ln_rnd(D128 x, Round rnd);
D128 d128_ln_ctx(D128 x, Context *ctx);

D128 d128_log10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_log10_tte(D128 x);
D128 d128_log10_rnd(D128 x, Round rnd);
D128 d128_log10_ctx(D128 x, Context *ctx);

// True iff x is exactly an integer power of ten (1 * 10^n) -- log10's fast path,
// and log10p1's RP rule.
bool isExactPowerOf10(D128 x);

#endif

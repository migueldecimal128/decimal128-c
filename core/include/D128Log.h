// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128LOG_H
#define DECIMAL128C_CORE_D128LOG_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 ln / log10. The finite non-zero magnitude is computed in the
// 48-digit D48 domain (D128LogD48.c: argument reduction, square-root reduction,
// an [11/12] Padé approximation), then rounded once into D128 with the caller's
// rounding.
//
// Correctly rounded, except that for arguments very close to 1 (for `exp` and
// `exp10`, very close to 0) the result can be 1 ulp off, almost always in a
// directed rounding mode (CrossPlatformArchitecture.md, "Transcendental
// accuracy").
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

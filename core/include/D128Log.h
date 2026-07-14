// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128LOG_H
#define DECIMAL128C_CORE_D128LOG_H

#include "Context.h"
#include "D128.h"
#include "D38.h"
#include "Round.h"

// IEEE 754-2019 ln / log10, via a [9,9] Pade rational approximation in the D38
// domain after argument reduction.

D128 d128_ln_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_ln_tte(D128 x);
D128 d128_ln_rnd(D128 x, Round rnd);
D128 d128_ln_ctx(D128 x, Context *ctx);

D128 d128_log10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_log10_tte(D128 x);
D128 d128_log10_rnd(D128 x, Round rnd);
D128 d128_log10_ctx(D128 x, Context *ctx);

// [9,9] Pade: P(z)/Q(z) via Horner with fused multiply-adds. Shared with exp.
D38 d38_padeEval(D38 zArg, const D38 *P, int pCount, const D38 *Q, int qCount);

// 38-digit ln / log10 of a positive finite-nonzero value (sign-stripped xd),
// before lowering to D128. logImplFNZ finalizes this; pow consumes it directly.
D38 d38_logMagnitude(D38 xd, bool isLog10);

#endif

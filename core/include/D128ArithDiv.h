// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ARITHDIV_H
#define DECIMAL128C_CORE_D128ARITHDIV_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754 decimal128 divide. d128_divide_rnd_ctxnull is the general body; the
// _tte/_rnd/_ctx forms are thin specializations.
//
// NOTE: divideInteger and the remainder operations are deferred -- they build
// on fma + roundToIntegral, which land with those arms.

D128 d128_divide_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
D128 d128_divide_tte(D128 x, D128 y);
D128 d128_divide_rnd(D128 x, D128 y, Round rnd);
D128 d128_divide_ctx(D128 x, D128 y, Context *ctx);

#endif

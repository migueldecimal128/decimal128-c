// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128EXP_H
#define DECIMAL128C_CORE_D128EXP_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 exp (e^x) and exp10 (10^x). The finite non-zero magnitude is
// computed in the 48-digit D48 domain (D128ExpD48.c: range reduction, a [12/12]
// Padé approximation, three squarings), then rounded once into D128 with the
// caller's rounding. A non-special result is irrational, hence always INEXACT.
//
// Correctly rounded, except that for arguments very close to 1 (for `exp` and
// `exp10`, very close to 0) the result can be 1 ulp off, almost always in a
// directed rounding mode (CrossPlatformArchitecture.md, "Transcendental
// accuracy").
D128 d128_exp_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_exp_tte(D128 x);
D128 d128_exp_rnd(D128 x, Round rnd);
D128 d128_exp_ctx(D128 x, Context *ctx);

D128 d128_exp10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_exp10_tte(D128 x);
D128 d128_exp10_rnd(D128 x, Round rnd);
D128 d128_exp10_ctx(D128 x, Context *ctx);

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128EXP_H
#define DECIMAL128C_CORE_D128EXP_H

#include "Context.h"
#include "D128.h"
#include "D38.h"
#include "Round.h"

// IEEE 754-2019 exp (e^x) and exp10 (10^x), via a [9,9] Pade approximation in
// the D38 domain after range reduction.

D128 d128_exp_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_exp_tte(D128 x);
D128 d128_exp_rnd(D128 x, Round rnd);
D128 d128_exp_ctx(D128 x, Context *ctx);

D128 d128_exp10_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_exp10_tte(D128 x);
D128 d128_exp10_rnd(D128 x, Round rnd);
D128 d128_exp10_ctx(D128 x, Context *ctx);

// 10^xd for a 38-digit argument, lowered to D128. exp10ImplFNZ lifts a D128 into
// this; pow feeds the full-precision y*log10(x) product directly.
D128 d128_exp10_from_d38(D38 xd, Round rounding, Context *ctxnull);

#endif

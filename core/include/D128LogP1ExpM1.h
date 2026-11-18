// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128LOGP1EXPM1_H
#define DECIMAL128C_CORE_D128LOGP1EXPM1_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 Section 9.2 lnp1(x) = ln(1 + x), computed in D48 with one
// final rounding: accurate for x near 0, where ln(1 + x) composed in
// decimal128 loses digits. Correctly rounded, except within the documented
// 1-ulp gap (CrossPlatformArchitecture.md, "Transcendental accuracy").
D128 d128_lnp1_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_lnp1_tte(D128 x);
D128 d128_lnp1_rnd(D128 x, Round rnd);
D128 d128_lnp1_ctx(D128 x, Context *ctx);

D128 d128_log2p1_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_log2p1_tte(D128 x);
D128 d128_log2p1_rnd(D128 x, Round rnd);
D128 d128_log2p1_ctx(D128 x, Context *ctx);

D128 d128_log10p1_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_log10p1_tte(D128 x);
D128 d128_log10p1_rnd(D128 x, Round rnd);
D128 d128_log10p1_ctx(D128 x, Context *ctx);

D128 d128_expm1_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_expm1_tte(D128 x);
D128 d128_expm1_rnd(D128 x, Round rnd);
D128 d128_expm1_ctx(D128 x, Context *ctx);

D128 d128_exp10m1_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_exp10m1_tte(D128 x);
D128 d128_exp10m1_rnd(D128 x, Round rnd);
D128 d128_exp10m1_ctx(D128 x, Context *ctx);

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ARITHMUL_H
#define DECIMAL128C_CORE_D128ARITHMUL_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754 decimal128 multiply. d128_multiply_rnd_ctxnull is the general body;
// the bare _tte keeps a cheaper 64x64 fast-path prologue, and _rnd/_ctx are
// thin specializations.

D128 d128_multiply_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
D128 d128_multiply_tte(D128 x, D128 y);
D128 d128_multiply_rnd(D128 x, D128 y, Round rnd);
D128 d128_multiply_ctx(D128 x, D128 y, Context *ctx);

// Square: x*x. The _tte form keeps a specialized 64x64 fast-path prologue.
D128 d128_square_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_square_tte(D128 x);
D128 d128_square_rnd(D128 x, Round rnd);
D128 d128_square_ctx(D128 x, Context *ctx);

#endif

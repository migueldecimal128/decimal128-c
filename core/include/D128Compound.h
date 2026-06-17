// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128COMPOUND_H
#define DECIMAL128C_CORE_D128COMPOUND_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 §9.2 compound(x, n) = (1+x)^n for x >= -1 and integer n. Form
// t = 1+x, reject x < -1, then delegate to pown(t, n).
D128 d128_compound_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull);
D128 d128_compound_tte(D128 x, int n);
D128 d128_compound_rnd(D128 x, int n, Round rnd);
D128 d128_compound_ctx(D128 x, int n, Context *ctx);

#endif

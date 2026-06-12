// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128SQRT_H
#define DECIMAL128C_CORE_D128SQRT_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 Section 5.4.1 squareRoot, correctly rounded. The finite
// non-zero magnitude is an exact integer square root in the unsigned domain.

D128 d128_sqrt_rnd_ctxnull(D128 x, Round rounding, Context *ctxnull);
D128 d128_sqrt_tte(D128 x);
D128 d128_sqrt_rnd(D128 x, Round rnd);
D128 d128_sqrt_ctx(D128 x, Context *ctx);

#endif

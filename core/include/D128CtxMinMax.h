// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128CTXMINMAX_H
#define DECIMAL128C_CORE_D128CTXMINMAX_H

#include "Context.h"
#include "D128.h"

// The _ctx forms of minimum/maximum: invalidOperation on a signaling NaN operand.

D128 d128_minimum_ctx(D128 x, D128 y, Context *ctx);
D128 d128_maximum_ctx(D128 x, D128 y, Context *ctx);
D128 d128_minimumNumber_ctx(D128 x, D128 y, Context *ctx);
D128 d128_maximumNumber_ctx(D128 x, D128 y, Context *ctx);
D128 d128_minimumMagnitude_ctx(D128 x, D128 y, Context *ctx);
D128 d128_maximumMagnitude_ctx(D128 x, D128 y, Context *ctx);
D128 d128_minimumMagnitudeNumber_ctx(D128 x, D128 y, Context *ctx);
D128 d128_maximumMagnitudeNumber_ctx(D128 x, D128 y, Context *ctx);

#endif

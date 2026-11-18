// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ROOTN_H
#define DECIMAL128C_CORE_D128ROOTN_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 Section 9.2 rootn(x, n) = x^(1/n) for integer n != 0.
// Correctly rounded, except within the documented 1-ulp gap
// (CrossPlatformArchitecture.md, "Transcendental accuracy").
D128 d128_rootn_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull);
D128 d128_rootn_tte(D128 x, int n);
D128 d128_rootn_rnd(D128 x, int n, Round rnd);
D128 d128_rootn_ctx(D128 x, int n, Context *ctx);

#endif

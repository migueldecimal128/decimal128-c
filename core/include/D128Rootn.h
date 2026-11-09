// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ROOTN_H
#define DECIMAL128C_CORE_D128ROOTN_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 §9.2 rootn(x, n) = x^(1/n) for integer n != 0. Power-of-two |n|
// uses repeated sqrt (in D48 with one final round when that takes two or more
// steps); otherwise |x|^(1/n) via pow with the sign restored for odd n.
//
// Correctly rounded, except that for arguments very close to 1 (for `exp` and
// `exp10`, very close to 0) the result can be 1 ulp off, almost always in a
// directed rounding mode (CrossPlatformArchitecture.md, "Transcendental
// accuracy").
D128 d128_rootn_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull);
D128 d128_rootn_tte(D128 x, int n);
D128 d128_rootn_rnd(D128 x, int n, Round rnd);
D128 d128_rootn_ctx(D128 x, int n, Context *ctx);

#endif

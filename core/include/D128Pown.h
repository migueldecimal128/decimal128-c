// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128POWN_H
#define DECIMAL128C_CORE_D128POWN_H

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 §9.2 pown(x, n): x raised to a signed integer power.
// d128_pown_rnd_ctxnull is the general body; _tte/_rnd/_ctx are thin.
//
// Correctly rounded, except that for arguments very close to 1 (for `exp` and
// `exp10`, very close to 0) the result can be 1 ulp off, almost always in a
// directed rounding mode (CrossPlatformArchitecture.md, "Transcendental
// accuracy").
D128 d128_pown_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull);
D128 d128_pown_tte(D128 x, int n);
D128 d128_pown_rnd(D128 x, int n, Round rnd);
D128 d128_pown_ctx(D128 x, int n, Context *ctx);

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128POWN_H
#define DECIMAL128C_CORE_D128POWN_H

// IEEE 754-2019 Section 9.2 pown(x, n): x raised to a signed integer power, as Go's
// math/decimal Pown computes it (multiple precision, MultiPrecisionPowers.c), plus two helpers that
// other operations share.

#include <stdbool.h>
#include <stdint.h>

#include "Context.h"
#include "D128.h"
#include "D48.h"
#include "Round.h"
#include "U128.h"

// IEEE 754-2019 Section 9.2 pown(x, n): x raised to a signed integer power.
// Correctly rounded: Go's math/decimal Pown (D128Pown.c, MultiPrecisionPowers.c).
D128 d128_pown_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull);
D128 d128_pown_tte(D128 x, int n);
D128 d128_pown_rnd(D128 x, int n, Round rnd);
D128 d128_pown_ctx(D128 x, int n, Context *ctx);

// +-1 carrying quantum exponent qExp (in [-33, 0]); coefficient is 10^(-qExp).
// Shared with pow's huge-integer-y branch (PowHugeIntegerExponentWorkOrder.md HY-4).
D128 d128_oneWithQExp(bool sign, int qExp);

// log1p(eps) by its series in D48, for |eps| < 10^-5 (shared with log1p).
D48 d48_log1pSeries(D48 eps);

#endif

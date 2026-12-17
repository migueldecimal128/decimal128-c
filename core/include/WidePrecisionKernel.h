// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_WIDEPRECISIONKERNEL_H
#define DECIMAL128C_CORE_WIDEPRECISIONKERNEL_H

// The wide-precision kernel: binary floating point of 6, then 12, 64-bit words, for the results
// the fixed-point paths cannot decide. Slow, simple and right: ported from decimal128-c-libbid
// 648b420 (src/bid_wide.c, src/bid_wide_impl.h), which checks it against a 20,000-bit oracle.

#include <stdbool.h>

#include "Context.h"
#include "D128.h"
#include "FixedPointExpLog.h" // u128
#include "Round.h"

typedef enum { WIDE_SINH, WIDE_COSH, WIDE_TANH, WIDE_ASINH, WIDE_ACOSH, WIDE_ATANH } WideHyperbolic;

// fn of x = (-1)^neg c 10^q, correctly rounded, with every flag. |x| below 10^5 for sinh and
// cosh; not 0, and inside the domain (acosh: x > 1; atanh: |x| < 1); not an exact result.
D128 widePrecisionHyperbolic(WideHyperbolic fn, bool neg, u128 c, int q, Round rounding, Context *ctxnull);

#endif

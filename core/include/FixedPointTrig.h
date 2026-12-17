// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_FIXEDPOINTTRIG_H
#define DECIMAL128C_CORE_FIXEDPOINTTRIG_H

// The half-revolution kernels in fixed point: sin and cos of pi g from a table of step 1/1024 and
// short series in 192 bits; for g below 2^-12 the series alone, on pi g normalized; tan and cot
// as sin times a Newton reciprocal of cos, and the reverse. Like FixedPointHyperbolic.h's
// function, it returns true with the correctly rounded result in *out and its flags in ctxnull
// when its error bound decides the rounding, and false, with no result and no flags, when it does
// not; the caller then takes the wide-precision kernel (widePrecisionTrigPi).

#include <stdbool.h>

#include "Context.h"
#include "D128.h"
#include "FixedPointExpLog.h"    // u128
#include "Round.h"
#include "WidePrecisionKernel.h" // WideTrigPi

// fn of pi g for the g that widePrecisionTrigPi takes: for cos, at least 10^-18.
bool fixedPointTrigPi(WideTrigPi fn, bool neg, u128 n, int k, int a, Round rounding, Context *ctxnull, D128 *out);

#endif

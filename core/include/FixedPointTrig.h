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

// sin, cos or tan of x = (-1)^xneg c 10^q, |x| at least 10^-20 and, for q above 0, c 10^q below
// 2^128: |x| / pi with 512 bits of 1/pi, its integer part split off exactly and its fraction folded
// as fixedPointTrigPi's caller does, then the same kernels. The bits a fraction loses near a
// multiple of pi/2 narrow the rounding window, so that a result it cannot decide goes to the wide-
// precision kernel (widePrecisionTrig).
bool fixedPointTrig(WideTrig fn, bool xneg, u128 c, int q, Round rounding, Context *ctxnull, D128 *out);

// The same for |x| from 10^-20 to below 10^-3, in a 4-word binary floating point and a window
// of 130 bits, for the short x whose series' first terms are exact in 34 digits and so leave the
// result too near a rounding boundary for fixedPointTrig.
bool fixedPointTrigNearZero(WideTrig fn, bool xneg, u128 c, int q, Round rounding, Context *ctxnull, D128 *out);

// c mod 10^k, and whether c / 10^k, rounded down, is odd: k from 1 to 34, c below 10^34.
u128 fixedFractionOfTen(u128 c, int k, bool *odd);

#endif

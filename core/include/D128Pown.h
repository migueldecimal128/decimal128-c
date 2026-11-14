// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128POWN_H
#define DECIMAL128C_CORE_D128POWN_H

#include <stdbool.h>
#include <stdint.h>

#include "Context.h"
#include "D128.h"
#include "D48.h"
#include "Round.h"
#include "U128.h"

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

// pown's D48-base bodies and coefficient-form exact rules, shared with compound
// (CompoundD48OnePlusXWorkOrder.md CX-2; Swift Core/D128Pown.swift).

// Left-to-right binary exponentiation m^n (n >= 1; n = 1 returns m) in D48. Stops at the first
// guard-band crossing and returns that value; pown_d48Positive / Negative test it.
D48 pown_d48Ladder(D48 m, int64_t n);

// m^n for n >= 2 over D48, rounded once into decimal128. `exact`: the true power
// is exact in decimal128 (pown_positiveExactCoeff), else Inexact is forced.
D128 pown_d48Positive(D48 m, int64_t n, bool exact, Round rounding, Context *ctxnull);

// 1/m^absPow (absPow >= 1) over D48, rounded once; the caller has already run the
// exact rule, so the result is inexact.
D128 pown_d48Negative(D48 m, int64_t absPow, Round rounding, Context *ctxnull);

// +-1 carrying quantum exponent qExp (in [-33, 0]); coefficient is 10^(-qExp).
// Shared with pow's huge-integer-y branch (PowHugeIntegerExponentWorkOrder.md HY-4).
D128 d128_oneWithQExp(bool sign, int qExp);

// c^n (n >= 1) has at most 34 significant digits.
bool pown_positiveExactCoeff(U128 c, int64_t n);

// Exact 1/v^m (m >= 1) for v = +-c*10^qExp, when it exists in decimal128: true and
// *out set, else false. An exact result takes the exponent nearest
// -m*preferredBaseQExp (the base's quantum exponent before any trailing zeros
// were stripped).
bool pown_negativeExactCoeff(bool xSign, U128 c, int qExp, int preferredBaseQExp, int64_t m,
                             Round rounding, Context *ctxnull, D128 *out);

// log1p(eps) by its series in D48, for |eps| < 10^-5 (shared with log1p).
D48 d48_log1pSeries(D48 eps);

#endif

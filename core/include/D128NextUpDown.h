// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128NEXTUPDOWN_H
#define DECIMAL128C_CORE_D128NEXTUPDOWN_H

#include "Context.h"
#include "D128.h"

// IEEE 754-2019 Section 5.3.1 nextUp / nextDown: the immediately larger /
// smaller representable value.

// The largest finite magnitude, (10^34 - 1) * 10^6111, with the given sign
// (also finalize's overflow saturation value).
D128 maxFiniteMagnitude(bool sign);
// The smallest finite (subnormal) magnitude, 1 * 10^-6176, with the given
// sign.
D128 minFiniteMagnitude(bool sign);

// Returns the smallest representable value greater than `x`.
// IEEE 754-2019 Section 5.3.1 `nextUp`.
//
// - For finite values, walks one ulp toward +inf.
// - `+inf` returns `+inf`; `-inf` returns the most-negative finite.
// - `+0` and `-0` return the smallest positive subnormal.
// - A quiet NaN is returned unchanged.
// - A signaling NaN is quieted; under a context, `invalidOperation`
//   is signaled. Under Quiet (`ctx == nil`), no flag is raised.
D128 d128_nextUp_ctxnull(D128 x, Context *ctxnull);
// Returns the largest representable value smaller than `x`.
// IEEE 754-2019 Section 5.3.1 `nextDown`.
//
// - For finite values, walks one ulp toward -inf.
// - `-inf` returns `-inf`; `+inf` returns the most-positive finite.
// - `+0` and `-0` return the smallest negative subnormal magnitude.
// - A quiet NaN is returned unchanged.
// - A signaling NaN is quieted; under a context, `invalidOperation`
//   is signaled. Under Quiet (`ctx == nil`), no flag is raised.
D128 d128_nextDown_ctxnull(D128 x, Context *ctxnull);

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128STRIPTRAILINGZEROS_H
#define DECIMAL128C_CORE_D128STRIPTRAILINGZEROS_H

#include "Context.h"
#include "D128.h"

// IEEE 754-2019 Section 5.3.3 stripTrailingZeros: remove up to maxToStrip
// trailing decimal zeros from the coefficient, raising qExp by the same count.
// The numeric value is unchanged; only the cohort representation differs.

// Returns this value with up to `maxToStrip` trailing decimal zeros
// removed from the coefficient, increasing `qExp` by the same count.
// The numeric value is unchanged.
//
// Non-finite values: infinities are returned unchanged; NaNs propagate
// (with sNaN quieted -- no flag raised under Quiet).
// Zeros collapse to the canonical zero with `qExp = 0`.
//
// - Parameter maxToStrip: Upper bound on zeros to remove. Defaults
//   to 99 which effectively means "strip all available".
D128 d128_stripTrailingZeros(D128 x, int maxToStrip);
D128 d128_stripTrailingZeros_ctx(D128 x, int maxToStrip, Context *ctx);
// Shared implementation. `ctx == nil` for Quiet, non-nil for ctx-aware.
D128 stripTrailingZerosImpl(D128 x, int maxToStrip, Context *ctxnull);

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128TOINTEGRAL_H
#define DECIMAL128C_CORE_D128TOINTEGRAL_H

#include <stdbool.h>
#include <stdint.h>

#include "Context.h"
#include "D128.h"
#include "Round.h"

// IEEE 754-2019 Section 5.3.1 roundToIntegral{*} and Section 5.4.1
// convertToInteger{*} for Int64.

// MARK: - roundToIntegral core + quiet/ctx wrappers

// Round x to an integral value in the given direction. ctxnull non-NULL routes
// flags; suppressInexact true matches the non-Exact IEEE variants (no inexact).
D128 roundToIntegral128(D128 x, Round rounding, Context *ctxnull, bool suppressInexact);

D128 d128_roundedToIntegral(D128 x);
D128 d128_roundedToIntegralRnd(D128 x, Round rounding);

// Non-Exact ctx variants (round, no inexact signal; sNaN still signals).
D128 d128_roundToIntegralTiesToEven_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTiesToAway_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTowardZero_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTowardPositive_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTowardNegative_ctx(D128 x, Context *ctx);

// SignalInexact (Exact) variants.
D128 d128_roundToIntegralTiesToEvenSignalInexact(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTiesToAwaySignalInexact(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTowardZeroSignalInexact(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTowardPositiveSignalInexact(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTowardNegativeSignalInexact(D128 x, Context *ctxnull);
D128 d128_roundToIntegralSignalInexact(D128 x, Context *ctx);

// MARK: - convertToInteger64 core + wrappers

int64_t d128ConvertToInt64(D128 x, Round rounding, bool suppressInexact, Context *ctxnull);

int64_t d128_toInt64TiesToEven(D128 x, Context *ctxnull);
int64_t d128_toInt64TiesToAway(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardZero(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardPositive(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardNegative(D128 x, Context *ctxnull);
int64_t d128_toInt64TiesToEvenSignalInexact(D128 x, Context *ctxnull);
int64_t d128_toInt64TiesToAwaySignalInexact(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardZeroSignalInexact(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardPositiveSignalInexact(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardNegativeSignalInexact(D128 x, Context *ctxnull);

#endif

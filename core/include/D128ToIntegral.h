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
D128 roundToIntegral128_ctxnull(D128 x, Round rounding, Context *ctxnull, bool suppressInexact);

D128 d128_roundToIntegral(D128 x);
D128 d128_roundToIntegral_rnd(D128 x, Round rounding);

// Non-Exact bare per-mode forwarders (IEEE 754-2019 §5.3.1 spec names; no flags).
D128 d128_roundToIntegralTiesToEven(D128 x);
D128 d128_roundToIntegralTiesToAway(D128 x);
D128 d128_roundToIntegralTowardZero(D128 x);
D128 d128_roundToIntegralTowardPositive(D128 x);
D128 d128_roundToIntegralTowardNegative(D128 x);

// Non-Exact ctx variants (round, no inexact signal; sNaN still signals).
D128 d128_roundToIntegralTiesToEven_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTiesToAway_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTowardZero_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTowardPositive_ctx(D128 x, Context *ctx);
D128 d128_roundToIntegralTowardNegative_ctx(D128 x, Context *ctx);

// SignalInexact (Exact) variants.
D128 d128_roundToIntegralTiesToEvenSignalInexact_ctxnull(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTiesToAwaySignalInexact_ctxnull(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTowardZeroSignalInexact_ctxnull(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTowardPositiveSignalInexact_ctxnull(D128 x, Context *ctxnull);
D128 d128_roundToIntegralTowardNegativeSignalInexact_ctxnull(D128 x, Context *ctxnull);
D128 d128_roundToIntegralSignalInexact(D128 x, Context *ctx);

// MARK: - convertToInteger64 core + wrappers

int64_t d128ConvertToInt64_ctxnull(D128 x, Round rounding, bool suppressInexact, Context *ctxnull);

int64_t d128_toInt64TiesToEven_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TiesToAway_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardZero_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardPositive_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardNegative_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TiesToEvenSignalInexact_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TiesToAwaySignalInexact_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardZeroSignalInexact_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardPositiveSignalInexact_ctxnull(D128 x, Context *ctxnull);
int64_t d128_toInt64TowardNegativeSignalInexact_ctxnull(D128 x, Context *ctxnull);

// MARK: - convertToInteger unsigned (UInt64)

// The unsigned mirror of the signed convertToInteger family: a directed form per
// rounding direction plus a SignalInexact ("Exact") twin. Rounds x to integral
// in the given direction and requires the result in [0, UINT64_MAX]; otherwise
// returns 0 and raises invalidOperation (NaN, infinity, a negative value whose
// rounded magnitude is >= 1, or a magnitude >= 2^64). A value in (-1, 0]
// (including -0) yields 0.
uint64_t d128ConvertToUInt64_ctxnull(D128 x, Round rounding, bool suppressInexact, Context *ctxnull);

uint64_t d128_toUInt64TiesToEven_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TiesToAway_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TowardZero_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TowardPositive_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TowardNegative_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TiesToEvenSignalInexact_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TiesToAwaySignalInexact_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TowardZeroSignalInexact_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TowardPositiveSignalInexact_ctxnull(D128 x, Context *ctxnull);
uint64_t d128_toUInt64TowardNegativeSignalInexact_ctxnull(D128 x, Context *ctxnull);

// MARK: - Range predicates

// Rounding-independent, conservative closed-interval range checks: report
// whether x is finite and within Int64 / UInt64 range so a convertToInteger
// cannot overflow. NaN / infinity -> false; d128_fitsUInt64 accepts -0 but
// rejects negative nonzero values.
bool d128_fitsInt64(D128 x);
bool d128_fitsUInt64(D128 x);

#endif

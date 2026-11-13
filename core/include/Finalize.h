// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_FINALIZE_H
#define DECIMAL128C_CORE_FINALIZE_H

#include <stdbool.h>

#include "Context.h"
#include "D128.h"
#include "Residue.h"
#include "Round.h"
#include "U128.h"
#include "U256.h"

// The rounding/packing heart: take a sign, exponent, coefficient, and a
// residue describing already-discarded digits, then round (per the rounding
// direction), handle the overflow/underflow/subnormal regions, signal the
// appropriate IEEE 754 flags on a (possibly NULL) context, and pack a
// canonical D128.

D128 finalize_128_ctxnull(bool sign, int qExpIn, U128 coeffIn, Residue residueIn,
                      Round rounding, Context *ctxnull);

D128 finalize_128_quiet(bool sign, int qExpIn, U128 coeffIn, Residue residueIn);

// Specialized finalizer for the unaligned add/subtract far paths. Same result
// as finalize_128_ctxnull, but with a narrowed contract the callers can prove:
//   - qExp >= -6176          (the aligned exponent never enters the underflow
//                             region: qAlign = mQ - shift, shift <= qDelta, so
//                             qAlign >= the smaller operand's exponent >= -6176)
//   - coeff < 10^35          (sum/difference of <=34-digit operands plus a guard
//                             digit -> at most one decade of precision trim)
// This lets it skip the underflow divert and the general digit-length scan,
// replacing them with a single 10^34 compare and (at most) a divide-by-10.
D128 finalizeAddSubFnz_128_ctxnull(bool sign, int qExpIn, U128 coeffIn, Residue residueIn,
                               Round rounding, Context *ctxnull);

// Further-specialized entry for the Fully/Borderline Swamped add and subtract
// cases, where the smaller operand lies at or below the result's least-
// significant digit and so contributes only a sub-ULP residue. The caller
// guarantees a narrower contract still:
//   - coeff != 0 and coeff < 10^34   (the larger operand filled to <= 34 digits;
//                                      no precision trim is ever needed)
//   - qExp in [-6176, 6111]
//   - residue != RESIDUE_EXACT       (a swamped operand is always inexact)
// This collapses finalize to: round, pack, and signal inexact -- skipping the
// 10^34 trim compare and the general round/pack machinery. The lone non-trivial
// case is a round-up that rolls 10^34-1 over the decade at the max exponent.
// (Add passes LT_HALF; subtract passes the borrow-inverted residue. The subtract
// caller pre-screens out coeff == 10^33, whose borrow would need the guard digit.)
D128 finalizeSwampedFnz_128_ctxnull(bool sign, int qExpIn, U128 coeffIn, Residue residueIn,
                                Round rounding, Context *ctxnull);

// Overflow / fully-swamped-underflow saturation (shared with the arithmetic
// cores). Signal on ctxnull when non-NULL.
D128 finalizeOverflow_ctxnull(bool sign, Round rounding, Context *ctxnull);
D128 finalizeUnderflowFullySwamped(bool sign, Round rounding, Context *ctxnull);

// Whether (qExp, coeff) is already a canonical decimal128 (coeff < 10^34 and
// qExp in range).
bool isCanonical34_128(int qExp, U128 coeff);

// The largest/smallest finite magnitudes (homed here for the overflow/underflow
// saturation; D128NextUpDown reuses them in Phase F).
D128 maxFiniteMagnitude(bool sign);
D128 minFiniteMagnitude(bool sign);

// Finalize a 256-bit wide product (multiply/fma). Dispatches to the 128-bit
// finalizer when the high half is zero, else the full-width path.
D128 finalize_256_ctxnull(bool sign, int qExpIn, U256 u256In, Residue residueIn,
                      Round rounding, Context *ctxnull);

#endif

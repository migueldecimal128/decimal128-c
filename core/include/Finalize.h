// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_FINALIZE_H
#define DECIMAL128C_CORE_FINALIZE_H

#include <stdbool.h>

#include "Context.h"
#include "D128.h"
#include "Residue.h"
#include "Round.h"
#include "U128.h"

// The rounding/packing heart: take a sign, exponent, coefficient, and a
// residue describing already-discarded digits, then round (per the rounding
// direction), handle the overflow/underflow/subnormal regions, signal the
// appropriate IEEE 754 flags on a (possibly NULL) context, and pack a
// canonical D128.

D128 finalize_128_ctx(bool sign, int qExpIn, U128 coeffIn, Residue residueIn,
                      Round rounding, Context *ctxnull);

D128 finalize_128_quiet(bool sign, int qExpIn, U128 coeffIn, Residue residueIn);

// Overflow / fully-swamped-underflow saturation (shared with the arithmetic
// cores). Signal on ctxnull when non-NULL.
D128 finalizeOverflow_ctx(bool sign, Round rounding, Context *ctxnull);
D128 finalizeUnderflowFullySwamped(bool sign, Round rounding, Context *ctxnull);

// Whether (qExp, coeff) is already a canonical decimal128 (coeff < 10^34 and
// qExp in range).
bool isCanonical34_128(int qExp, U128 coeff);

// The largest/smallest finite magnitudes (homed here for the overflow/underflow
// saturation; D128NextUpDown reuses them in Phase F).
D128 maxFiniteMagnitude(bool sign);
D128 minFiniteMagnitude(bool sign);

// NOTE (Phase D): finalize_256_ctx / finalizeFullWidth_256_ctx /
// finalizeUnderflowRegion_256_ctx are deferred -- they finalize the 256-bit
// products of wide arithmetic and need the 256-bit divPow10 path.

#endif

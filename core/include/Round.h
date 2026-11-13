// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_ROUND_H
#define DECIMAL128C_CORE_ROUND_H

#include <stdbool.h>

#include "Residue.h"

// The five IEEE 754 rounding directions. The integer values are load-bearing:
// they index the packed bit-tables in Round.c (XPlatformCoreArchitecture
// Section 6.4), so do not reorder. C carries the value as a plain int (§6.3),
// mirroring the Swift `Round` struct's `code` field.
typedef int Round;

enum {
    ROUND_TIES_TO_EVEN = 0,
    ROUND_TIES_TO_AWAY = 1,
    ROUND_TOWARD_ZERO = 2,
    ROUND_TOWARD_POSITIVE = 3,
    ROUND_TOWARD_NEGATIVE = 4
};

// The rounding direction to apply to the magnitude of a value with this sign:
// towardPositive/towardNegative swap on a negative sign; the rest are unchanged.
// For callers that compute on |x| and reattach the sign afterwards.
Round forMagnitude(Round roundingCode, bool sign);

// Whether a truncated magnitude rounds up under this direction, given the
// result sign, the parity of the retained low digit, and the discarded
// residue.
bool needsRoundUp(Round rounding, bool sign, bool isOdd, Residue residue);

// Whether overflow under this rounding direction produces infinity (vs. the
// largest representable finite magnitude).
bool roundingOverflowsToInfinity(Round rounding, bool sign);

// Whether underflow under this rounding direction collapses to zero (vs. the
// smallest representable subnormal magnitude).
bool roundingUnderflowsToZero(Round rounding, bool sign);

#endif

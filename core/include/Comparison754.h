// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_COMPARISON754_H
#define DECIMAL128C_CORE_COMPARISON754_H

#include "Verify.h"

// Comparison754 is the Core's compare currency (used by the compare cores and
// the IEEE 754 predicate family). The constant values ARE the tri-state
// boundary codes, so the cores cross the wrapper/core boundary with the raw
// value -- no mapping table, no conversion. The same constants are the single
// point that names those codes for callers of the d128_comparePartial* int API, so the
// two can never drift.
//
// C carries the value as a plain int (§6.3); the enum names the codes.
typedef int Comparison754;

enum {
    CMP754_LT = 0,
    CMP754_EQ = 1,
    CMP754_GT = 2,
    CMP754_UNORDERED = 3
};

// Maps a signum (-1/0/1) to LT/EQ/GT by shifting it into the raw-value domain
// (signum + 1). Never yields UNORDERED -- that is set explicitly on the NaN
// path.
static inline Comparison754 comparison754_fromSignum(int signum) {
    verify("", signum >= -1 && signum <= 1);
    return signum + 1;
}

#endif

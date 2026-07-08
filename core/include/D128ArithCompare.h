// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128ARITHCOMPARE_H
#define DECIMAL128C_CORE_D128ARITHCOMPARE_H

#include <stdbool.h>

#include "Comparison754.h"
#include "Context.h"
#include "D128.h"

// IEEE 754 comparison: the tri-state cores, the Int boundary shims, the
// magnitude compare (shared with add/sub/mul), and the 22 required predicates
// (quiet + signaling), in both quiet and ctx-aware forms.

// Tri-state cores. Quiet: signals only on sNaN; signaling: on any NaN. The
// non-ctx forms discard flags; the _ctx forms accumulate invalidOperation.
Comparison754 comparePartialQuiet754(D128 x, D128 y);
Comparison754 comparePartialSignaling754(D128 x, D128 y);
Comparison754 comparePartialQuiet754_ctx(D128 x, D128 y, Context *ctx);
Comparison754 comparePartialSignaling754_ctx(D128 x, D128 y, Context *ctx);

// Magnitude compare of two finite-non-zero values: -1 / 0 / 1. Shared with the
// arithmetic cores (add/sub).
int cmpMagFnzFnz(D128 x, D128 y);

// Public Int boundary (CMP754_* codes).
int d128_comparePartial(D128 x, D128 y);
int d128_comparePartialSignaling(D128 x, D128 y);
int d128_comparePartial_ctx(D128 x, D128 y, Context *ctx);
int d128_comparePartialSignaling_ctx(D128 x, D128 y, Context *ctx);

// Quiet Boolean predicates (no ctx).
bool d128_isEqual(D128 x, D128 y);
bool d128_isNotEqual(D128 x, D128 y);
bool d128_isLess(D128 x, D128 y);
bool d128_isLessEqual(D128 x, D128 y);
bool d128_isGreater(D128 x, D128 y);
bool d128_isGreaterEqual(D128 x, D128 y);
bool d128_isUnordered(D128 x, D128 y);
bool d128_isOrdered(D128 x, D128 y);
bool d128_isNotGreater(D128 x, D128 y);
bool d128_isNotLess(D128 x, D128 y);
bool d128_isGreaterUnordered(D128 x, D128 y);
bool d128_isLessUnordered(D128 x, D128 y);

// Quiet Boolean predicates (ctx-aware).
bool d128_isEqual_ctx(D128 x, D128 y, Context *ctx);
bool d128_isNotEqual_ctx(D128 x, D128 y, Context *ctx);
bool d128_isLess_ctx(D128 x, D128 y, Context *ctx);
bool d128_isLessEqual_ctx(D128 x, D128 y, Context *ctx);
bool d128_isGreater_ctx(D128 x, D128 y, Context *ctx);
bool d128_isGreaterEqual_ctx(D128 x, D128 y, Context *ctx);
bool d128_isUnordered_ctx(D128 x, D128 y, Context *ctx);
bool d128_isOrdered_ctx(D128 x, D128 y, Context *ctx);
bool d128_isNotGreater_ctx(D128 x, D128 y, Context *ctx);
bool d128_isNotLess_ctx(D128 x, D128 y, Context *ctx);
bool d128_isGreaterUnordered_ctx(D128 x, D128 y, Context *ctx);
bool d128_isLessUnordered_ctx(D128 x, D128 y, Context *ctx);

// Signaling Boolean predicates (no ctx).
bool d128_isEqualSignaling(D128 x, D128 y);
bool d128_isNotEqualSignaling(D128 x, D128 y);
bool d128_isLessSignaling(D128 x, D128 y);
bool d128_isLessEqualSignaling(D128 x, D128 y);
bool d128_isGreaterSignaling(D128 x, D128 y);
bool d128_isGreaterEqualSignaling(D128 x, D128 y);
bool d128_isUnorderedSignaling(D128 x, D128 y);
bool d128_isOrderedSignaling(D128 x, D128 y);
bool d128_isNotGreaterSignaling(D128 x, D128 y);
bool d128_isNotLessSignaling(D128 x, D128 y);
bool d128_isGreaterUnorderedSignaling(D128 x, D128 y);
bool d128_isLessUnorderedSignaling(D128 x, D128 y);

// Signaling Boolean predicates (ctx-aware).
bool d128_isEqualSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isNotEqualSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isLessSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isLessEqualSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isGreaterSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isGreaterEqualSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isUnorderedSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isOrderedSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isNotGreaterSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isNotLessSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isGreaterUnorderedSignaling_ctx(D128 x, D128 y, Context *ctx);
bool d128_isLessUnorderedSignaling_ctx(D128 x, D128 y, Context *ctx);

#endif

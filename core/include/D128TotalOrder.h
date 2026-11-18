// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128TOTALORDER_H
#define DECIMAL128C_CORE_D128TOTALORDER_H

#include <stdbool.h>

#include "D128.h"

// IEEE 754 Section 5.10 totalOrder. Ordering (least to greatest):
//   -qNaN < -sNaN < -Inf < -finite < -0 < +0 < +finite < +Inf < +sNaN < +qNaN
// Within a finite cohort: positives order smaller-exponent-first, negatives
// larger-exponent-first; NaNs order by (sign-adjusted) payload.

// Returns `true` iff `x` totalOrders before-or-equal-to `other`.
bool d128_isTotallyOrdered(D128 x, D128 other);
// Returns `true` iff `|x|` totalOrders before-or-equal-to `|other|`.
bool d128_isTotallyOrderedMag(D128 x, D128 other);

// Internal: returns negative / 0 / positive, like memcmp.
int d128_compareTotal(D128 x, D128 y);
int d128_compareTotalMag(D128 x, D128 y);

#endif

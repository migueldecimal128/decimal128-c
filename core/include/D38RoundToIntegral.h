// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D38ROUNDTOINTEGRAL_H
#define DECIMAL128C_CORE_D38ROUNDTOINTEGRAL_H

#include <stdint.h>

#include "D38.h"

// Round x to an integral value, ties away from zero (the exp range reduction's
// n = round(x / ln10)).
D38 d38_roundToIntegralTiesToAway(D38 x);

// Round x to an integral value toward negative infinity (floor); pow's
// preferred exponent floor(y * Q(x)).
D38 d38_roundToIntegralTowardNegative(D38 x);

// x's exact integer value when it is an exact integer in Int64 range; else the
// INT64_MIN sentinel.
int64_t d38_toLongOrMin(D38 x);

#endif

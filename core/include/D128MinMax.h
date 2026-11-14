// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128MINMAX_H
#define DECIMAL128C_CORE_D128MINMAX_H

#include "Context.h"
#include "D128.h"

// IEEE 754-2019 Section 5.3.1 minimum/maximum -- eight variants over three axes
// (min/max, numeric/not, magnitude/not). The quiet forms are flag-free except a
// process-wide signal on sNaN. The _ctx forms are in D128CtxMinMax.h.

D128 d128_minimum(D128 x, D128 y);
D128 d128_maximum(D128 x, D128 y);
D128 d128_minimumNumber(D128 x, D128 y);
D128 d128_maximumNumber(D128 x, D128 y);
D128 d128_minimumMagnitude(D128 x, D128 y);
D128 d128_maximumMagnitude(D128 x, D128 y);
D128 d128_minimumMagnitudeNumber(D128 x, D128 y);
D128 d128_maximumMagnitudeNumber(D128 x, D128 y);

#endif

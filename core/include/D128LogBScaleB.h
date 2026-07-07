// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128LOGBSCALEB_H
#define DECIMAL128C_CORE_D128LOGBSCALEB_H

#include <stdbool.h>
#include <stdint.h>

#include "Context.h"
#include "D128.h"

// IEEE 754-2019 logB / scaleB / quantize / sameQuantum / quantum.

// logB(x): the adjusted (scientific) exponent as a D128 (Section 5.3.3).
D128 d128_logB_ctxnull(D128 x, Context *ctxnull);

// scaleB(x): x * 10^pow10Delta, rounded within ctx (Section 5.3.3).
D128 d128_scaleB_ctxnull(D128 x, int pow10Delta, Context *ctxnull);

// True iff x and other share the same quantum (encoded exponent) (Section 5.7.3).
bool d128_isSameQuantum(D128 x, D128 other);

// The quantum (encoded exponent) of x, or INT64_MIN (signals invalid) if x is
// non-finite.
int64_t d128_quantumInt_ctxnull(D128 x, Context *ctxnull);

// quantize(x, y): x rescaled to y's quantum, keeping x's sign (Section 5.3.2).
// d128_quantize_rnd_ctxnull is the general body; the rungs forward into it,
// mirroring d128_divide_* (rounding as a value; sink optional).
D128 d128_quantize_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
D128 d128_quantize_tte(D128 x, D128 y);
D128 d128_quantize_rnd(D128 x, D128 y, Round rnd);
D128 d128_quantize_ctx(D128 x, D128 y, Context *ctx);

#endif

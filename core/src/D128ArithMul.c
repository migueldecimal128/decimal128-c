// SPDX-License-Identifier: MIT
#include "D128ArithMul.h"

#include <stddef.h> // NULL

#include "Finalize.h"  // finalize_256_ctxnull
#include "Tier0.h"     // ushr_64_64
#include "U256Mul.h"   // mul_256_128x128
#include "Verify.h"

// Slow entry: the wide 128*128->256 product (with its own fits-in-112
// early-out before finalize), plus the zero and non-finite cases. Kept out of
// line so the fast entry stays small; square's fast entry also tail-calls
// it.
PRIM_NOINLINE D128 d128_multiply_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    // Declared in D128ArithMul.h; the fast entry, the _tte/_rnd/_ctx wrappers and the
    // square fast entry are static inline there.
    int64_t xHi49 = d128_hi49(x);
    int64_t yHi49 = d128_hi49(y);
    U256 prod = mul_256_128x128(x.ubdLo64, xHi49, y.ubdLo64, yHi49);
    int64_t hi49Sum = xHi49 + yHi49;
    int prodQExp = d128_qExp(x) + d128_qExp(y);
    bool prodSignFlag = d128_signFlag(x) != d128_signFlag(y);
    if (ushr_64_64(hi49Sum, 48) == 0 && prodQExp >= -6176 && prodQExp <= 6111
        && ((prod.dw3 | prod.dw2) == 0 && ushr_64_64(prod.dw1, 48) == 0)) {
        // Secondary fast return: coefficients too wide for the 64x64 guard, but
        // the full product still fits in 112 bits canonical -> skip finalize.
        U128 lo = {.dw0 = prod.dw0, .dw1 = prod.dw1};
        return d128_fromSignQExpCoeff(prodSignFlag, prodQExp, lo);
    }
    if (bothFinite(x, y)) {
        // Reuse the product computed above (no recompute) and round.
        return finalize_256_ctxnull(prodSignFlag, prodQExp, prod, RESIDUE_EXACT, rounding, ctxnull);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    verify("", d128_isINF(x) || d128_isINF(y));
    if ((d128_isINF(x) && d128_isZER(y)) || (d128_isINF(y) && d128_isZER(x))) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_MUL_ZERO_BY_INFINITY, D128_QNAN0);
    }
    return d128_infinity(prodSignFlag);
}

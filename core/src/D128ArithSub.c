// SPDX-License-Identifier: MIT
#include "D128ArithSub.h"

#include "D128ArithAdd.h"        // d128_add_rnd_ctxnull, addFnzFnz_rnd_ctxnull
#include "D128NonComputational.h"

// Cold path (declared in D128ArithSub.h; the fast entry + _tte/_rnd/_ctx
// wrappers are PRIM_ALWAYS_INLINE there). NaN, non-finite, zero, and general
// (unaligned / equal-magnitude) cases. Delegates to add via
// subtract(x, y) = add(x, negate(y)).
PRIM_NOINLINE D128 d128_subtract_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    D128 yNeg = d128_negate(y);
    if (d128_isNonFinite(x) || d128_isNonFinite(yNeg) || d128_isZER(x) || d128_isZER(yNeg)) {
        return d128_add_rnd_ctxnull(x, yNeg, rounding, ctxnull);
    }
    return addFnzFnz_rnd_ctxnull(x, yNeg, rounding, ctxnull);
}

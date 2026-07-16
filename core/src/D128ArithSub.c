// SPDX-License-Identifier: MIT
#include "D128ArithSub.h"

#include <stddef.h> // NULL

#include "D128ArithAdd.h"        // d128_add_rnd_ctxnull, addFnzFnz_rnd_ctxnull
#include "D128NonComputational.h"
#include "Tier0.h"               // ushr_64_64
#include "U128Arith.h"           // add/isZero/subAbs/Diff128Swap, fromLoHi

// MARK: - Subtract

static D128 d128_subtract_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);

// Fast entry: the same-exponent hot path (unlike-sign magnitude add, or
// like-sign magnitude subtract with a nonzero difference) inlines here;
// everything else tail-calls the cold d128_subtract_slow_rnd_ctxnull.
D128 d128_subtract_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    int64_t xHi49 = d128_hi49(x);
    int64_t yHi49 = d128_hi49(y);
    int64_t hi49Sum = xHi49 + yHi49;
    if (ushr_64_64(hi49Sum, 48) == 0 && d128_qExp(x) == d128_qExp(y)) {
        if (d128_qExpAndSignBit(x) != d128_qExpAndSignBit(y)) {
            U128 coeffSum = add_128_128x128(x.ubdLo64, xHi49, y.ubdLo64, yHi49);
            return d128_fromPackedQExpCoeff(d128_qExpAndSignBit(x), coeffSum);
        }
        Diff128Swap ds = subAbs_d128swap_128x128(x.ubdLo64, xHi49, y.ubdLo64, yHi49);
        if (!isZero_bool_128(ds.diffDw0, ds.diffDw1)) {
            int64_t resultQExpAndSignBit = d128_qExpAndSignBit(x) ^ ((ds.swap) ? 1 : 0);
            return d128_fromPackedQExpCoeff(resultQExpAndSignBit,
                                            fromLoHi_128_64x64(ds.diffDw0, ds.diffDw1));
        }
    }
    return d128_subtract_slow_rnd_ctxnull(x, y, rounding, ctxnull);
}

// Cold path: NaN, non-finite, zero, and general (unaligned / equal-magnitude)
// cases. Delegates to add via subtract(x, y) = add(x, negate(y)).
static D128 d128_subtract_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    D128 yNeg = d128_negate(y);
    if (d128_isNonFinite(x) || d128_isNonFinite(yNeg) || d128_isZER(x) || d128_isZER(yNeg)) {
        return d128_add_rnd_ctxnull(x, yNeg, rounding, ctxnull);
    }
    return addFnzFnz_rnd_ctxnull(x, yNeg, rounding, ctxnull);
}

D128 d128_subtract_tte(D128 x, D128 y) {
    return d128_subtract_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL);
}

D128 d128_subtract_rnd(D128 x, D128 y, Round rnd) {
    return d128_subtract_rnd_ctxnull(x, y, rnd, NULL);
}

D128 d128_subtract_ctx(D128 x, D128 y, Context *ctx) {
    return d128_subtract_rnd_ctxnull(x, y, ctx->round, ctx);
}

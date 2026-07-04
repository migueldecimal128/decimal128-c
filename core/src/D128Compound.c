// SPDX-License-Identifier: MIT
#include "D128Compound.h"

#include <stddef.h> // NULL

#include "D128ArithAddSub.h" // d128_add_rnd_ctxnull
#include "D128Pown.h"        // d128_pown_rnd_ctxnull
#include "InvalidCause.h"
#include "Verify.h"

// Ported from the Swift reference (D128Compound.swift).

static D128 compoundFNZ(D128 x, int n, Round rounding, Context *ctxnull) {
    // t = 1 + x.
    D128 t = d128_add_rnd_ctxnull(d128_fromInt64(1), x, rounding, ctxnull);
    if (d128_signFlag(t) && !d128_isZER(t)) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_COMPOUND_X_LT_NEG_ONE); // x < -1
    }
    if (n == 0) {
        return d128_fromInt64(1);
    }
    if (d128_isZER(t)) {
        // x = -1 exactly.
        if (n < 0) {
            return ctxSignalDivByZero_ctxnull(ctxnull, false); // +inf
        }
        // n > 0 -> +0 with the preferred exponent floor(n*min(0, Q(x))).
        int nCapped = (n < 10000) ? n : 10000;
        int qx = d128_qExp(x);
        return d128_zero(false, nCapped * ((qx < 0) ? qx : 0));
    }
    D128 result = d128_pown_rnd_ctxnull(t, n, rounding, ctxnull);
    if (d128_isZER(result)) {
        int64_t absN = ((int64_t)n < 0) ? -(int64_t)n : (int64_t)n;
        int qx = d128_qExp(x);
        int64_t qp = absN * (int64_t)((qx < 0) ? qx : 0);
        if (qp > 6111) { qp = 6111; }
        if (qp < -6176) { qp = -6176; }
        return d128_zero(false, (int)qp);
    }
    return result;
}

D128 d128_compound_rnd_ctxnull(D128 x, int n, Round rounding, Context *ctxnull) {
    if (d128_isFIN(x)) {
        if (d128_isZER(x)) {
            return d128_fromInt64(1); // (1 +- 0)^n = 1
        }
        return compoundFNZ(x, n, rounding, ctxnull);
    }
    if (d128_isNAN(x)) {
        // compound(x, 0) is 1 for a quiet NaN (IEEE 754-2019 §9.2).
        if (n == 0 && d128_isQNAN(x)) {
            return d128_fromInt64(1);
        }
        return ctxNanOperand1_ctxnull(ctxnull, x);
    }
    verify("", d128_isINF(x));
    if (d128_signFlag(x)) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_COMPOUND_X_LT_NEG_ONE); // -inf < -1
    }
    if (n > 0) { return D128_POS_INFINITY; } // (1 + inf)^(n>0) = +inf
    if (n == 0) { return d128_fromInt64(1); }  // compound(+inf, 0) = 1
    return d128_zero(false, 0);              // n < 0 -> +0
}

D128 d128_compound_tte(D128 x, int n) { return d128_compound_rnd_ctxnull(x, n, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_compound_rnd(D128 x, int n, Round rnd) { return d128_compound_rnd_ctxnull(x, n, rnd, NULL); }
D128 d128_compound_ctx(D128 x, int n, Context *ctx) { return d128_compound_rnd_ctxnull(x, n, ctx->round, ctx); }

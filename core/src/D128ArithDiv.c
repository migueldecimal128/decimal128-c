// SPDX-License-Identifier: MIT
#include "D128ArithDiv.h"

#include <stddef.h> // NULL

#include "Finalize.h"   // finalize_128_ctx
#include "MulPow10.h"   // mulPow10_256_128
#include "U128Arith.h"  // fromLoHi_128_64x64
#include "U128Strip.h"  // strip_s128sc_128, Stripped128StripCount
#include "U256Div.h"    // u256DivResidue_128
#include "Verify.h"

static D128 divFnzFnz_rnd_ctx(D128 x, D128 y, bool resultSign, Round rounding, Context *ctxnull) {
    int digitLenDelta = d128_digitLen(x) - d128_digitLen(y);
    int numeratorScale = 34 - digitLenDelta;
    verify("", numeratorScale > 0);

    // Scale x up so the quotient carries a full 34 (+1 guard) digits.
    U256 scaledNumerator = mulPow10_256_128(x.ubdLo64, d128_hi49(x), numeratorScale);
    Quot128Residue qr = u256DivResidue_128(scaledNumerator, d128_u128(y));
    U128 quot = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = qr.residue;

    int qPreferred = d128_qExp(x) - d128_qExp(y);
    int qZ = qPreferred - numeratorScale;
    U128 coefficient = quot;

    // Exact quotient below the preferred exponent: strip trailing zeros back
    // toward the preferred exponent (preserves the natural cohort).
    if (residue == RESIDUE_EXACT && qZ < qPreferred) {
        Stripped128StripCount ss = strip_s128sc_128(coefficient.dw0, coefficient.dw1,
                                                    qPreferred - qZ);
        coefficient = fromLoHi_128_64x64(ss.strippedDw0, ss.strippedDw1);
        qZ += ss.stripCount;
    }

    return finalize_128_ctx(resultSign, qZ, coefficient, residue, rounding, ctxnull);
}

D128 d128_divide_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    bool resultSign = d128_signFlag(x) != d128_signFlag(y);
    if (bothFinite(x, y)) {
        if (d128_isNotZER(x) && d128_isNotZER(y)) {
            return divFnzFnz_rnd_ctx(x, y, resultSign, rounding, ctxnull);
        }
        if (d128_isZER(x) && d128_isZER(y)) {
            return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_ZERO_BY_ZERO);
        }
        if (d128_isZER(x)) {
            return d128_zero(resultSign, d128_qExp(x) - d128_qExp(y));
        }
        return ctxSignalDivByZero(ctxnull, resultSign);
    }
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2(ctxnull, x, y);
    }
    verify("", d128_isINF(x) || d128_isINF(y));
    if (d128_isINF(x) && d128_isINF(y)) {
        return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_DIV_INF_BY_INF);
    }
    if (d128_isINF(y)) {
        return d128_zero(resultSign, -6176);
    }
    return d128_infinity(resultSign);
}

D128 d128_divide_tte(D128 x, D128 y) {
    return d128_divide_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL);
}

D128 d128_divide_rnd(D128 x, D128 y, Round rnd) {
    return d128_divide_rnd_ctxnull(x, y, rnd, NULL);
}

D128 d128_divide_ctx(D128 x, D128 y, Context *ctx) {
    return d128_divide_rnd_ctxnull(x, y, ctx->round, ctx);
}

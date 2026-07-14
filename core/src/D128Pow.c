// SPDX-License-Identifier: MIT
#include "D128Pow.h"

#include <stddef.h> // NULL
#include <stdint.h> // INT32_MIN, INT32_MAX

#include "D128ArithCompare.h"       // cmpMagFnzFnz
#include "D128Exp.h"                // d128_exp10_from_d38
#include "D128Log.h"                // d38_logMagnitude
#include "D128Pown.h"               // d128_pown_rnd_ctxnull
#include "D128StripTrailingZeros.h" // d128_stripTrailingZeros
#include "D128ToIntegral.h"         // d128_toInt64TowardZero_ctxnull
#include "D38.h"                    // d38_multiply, d38_fromInt32, accessors
#include "D38RoundToIntegral.h"     // d38_roundToIntegralTowardNegative, d38_toLongOrMin
#include "DivPow10.h"               // div_128_pow10_q128res, Quot128Residue
#include "InvalidCause.h"
#include "MulPow10.h"               // mulPow10_128_128

// Ported from the Swift reference (D128Pow.swift).

#define Q_MAX 6111
#define Q_TINY (-6176)

// MARK: integrality

static bool d128_isExactIntegral(D128 x) {
    if (!d128_isFIN(x)) { return false; }
    if (d128_isZER(x)) { return true; }
    int q = d128_qExp(x);
    if (q >= 0) { return true; }
    int drop = -q;
    int digitLen = d128_digitLen(x);
    if (drop >= digitLen) { return false; } // |x| < 1, nonzero
    Quot128Residue qr = div_128_pow10_q128res(d128_u128(x), drop);
    return qr.residue == RESIDUE_EXACT;
}

static bool d128_isOddIntegral(D128 x) {
    int q = d128_qExp(x);
    if (q > 0) { return false; } // a multiple of 10
    U128 c = d128_u128(x);
    if (q == 0) { return (c.dw0 & 1) != 0; }
    Quot128Residue qr = div_128_pow10_q128res(c, -q);
    return (qr.quotDw0 & 1) != 0;
}

// MARK: special classes (non-integer y)

static D128 powZerFnz(D128 y, Context *ctxnull) {
    if (d128_signFlag(y)) { return ctxSignalDivByZero_ctxnull(ctxnull, false); } // y < 0 -> +inf
    return d128_zero(false, 0);                                          // y > 0 -> +0
}

static D128 powInfFnz(D128 y) {
    if (d128_signFlag(y)) { return d128_zero(false, 0); } // y < 0 -> +0
    return D128_POS_INFINITY;                             // y > 0 -> +inf
}

static D128 powFnzInf(D128 x, D128 y) {
    if (d128_isFNZ(x) && cmpMagFnzFnz(x, d128_fromInt64(1)) == 0) { return d128_fromInt64(1); }
    bool xLessThanOne = d128_isFNZ(x) && d128_sciExp(x) < 0;
    bool yNeg = d128_signFlag(y);
    return (xLessThanOne != yNeg) ? d128_zero(false, 0) : D128_POS_INFINITY;
}

// MARK: exact builders

static D128 applyPreferredScale(D128 x, int preferredQExp) {
    int xQ = d128_qExp(x);
    int qDelta = xQ - preferredQExp;
    if (qDelta == 0) { return x; }
    if (qDelta > 0) {
        // Lower the exponent toward preferred by padding trailing zeros.
        int headroom = 34 - d128_digitLen(x);
        int hr2 = xQ - Q_TINY;
        if (hr2 < headroom) { headroom = hr2; }
        if (qDelta <= headroom) {
            U128 c = d128_u128(x);
            U128 scaled = mulPow10_128_128(c.dw0, c.dw1, qDelta);
            return decimalFNZ_64x64(d128_signFlag(x), xQ - qDelta, scaled.dw0, scaled.dw1);
        }
        return x;
    }
    // qDelta < 0: raise the exponent toward preferred by stripping trailing zeros.
    return d128_stripTrailingZeros(x, -qDelta);
}

static int powPreferredQExp(D128 x, D128 y, D38 yd) {
    int qX = d128_qExp(x);
    if (qX == 0) { return 0; }
    if (d128_sciExp(y) >= 5) { return (d128_signFlag(y)) ? Q_TINY : Q_MAX; }
    D38 prod = d38_multiply(yd, d38_fromInt32(qX));
    D38 floored = d38_roundToIntegralTowardNegative(prod);
    int64_t l = d38_toLongOrMin(floored);
    if (l > Q_MAX) { l = Q_MAX; }
    if (l < Q_TINY) { l = Q_TINY; }
    return (int)l;
}

// MARK: finite non-zero core

static D128 powFnzFnz(D128 x, D128 y, Round rounding, Context *ctxnull) {
    // Negative base with non-integer exponent -> invalid.
    if (d128_signFlag(x)) {
        return ctxSignalInvalidOperationQNan(ctxnull,
                                             INVALID_CAUSE_POWER_OF_NEG_BASE_NON_INTEGER_EXPONENT);
    }
    D38 xd = d38_fromSignQExp_64x64(false, d128_qExp(x), x.ubdLo64, d128_hi49(x));
    D38 yd = d38_fromSignQExp_64x64(d128_signFlag(y), d128_qExp(y), y.ubdLo64, d128_hi49(y));

    // x^y = exp10(y * log10(x)), full 38-digit precision through the product.
    D38 log10X = d38_logMagnitude(xd, true);
    D38 yLog10X = d38_multiply(yd, log10X);
    D128 result = d128_exp10_from_d38(yLog10X, rounding, ctxnull);

    // GDAS preferred exponent floor(y * Q(x)) (only for a finite-nonzero result).
    if (d128_isFNZ(result)) {
        return applyPreferredScale(result, powPreferredQExp(x, y, yd));
    }
    return result;
}

// MARK: ladder

D128 d128_pow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    // Integer exponent -> pown. Covers y = 0 (-> 1 for any x), every integer
    // power, and zero/inf/nan bases with integer y (pown owns those classes).
    if (d128_isExactIntegral(y)) {
        int64_t n = d128_toInt64TowardZero_ctxnull(y, NULL);
        if (n > (int64_t)INT32_MIN && n <= (int64_t)INT32_MAX) {
            return d128_pown_rnd_ctxnull(x, (int)n, rounding, ctxnull);
        }
        // |y| too large for pown: only a magnitude-1 base stays finite.
        if (d128_isFNZ(x) && cmpMagFnzFnz(x, d128_fromInt64(1)) == 0) {
            bool neg = d128_signFlag(x) && d128_isOddIntegral(y);
            return (neg) ? d128_fromInt64(-1) : d128_fromInt64(1);
        }
        // else fall through: a huge integer y overflows/underflows in the matrix.
    }

    // NaN operands (y is not an exact integer here).
    if (d128_isNAN(x) || d128_isNAN(y)) {
        // pow(1, qNaN) = 1 with no exception (IEEE 754-2019 §9.2).
        if (d128_isFNZ(x) && !d128_signFlag(x) && d128_isQNAN(y) &&
            cmpMagFnzFnz(x, d128_fromInt64(1)) == 0) {
            return d128_fromInt64(1);
        }
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }

    // x, y finite or infinite; y is non-integer (so y may be inf).
    if (d128_isZER(x)) {
        if (d128_isINF(y)) {
            // pow(+-0, +-inf): y > 0 -> +0, y < 0 -> +inf (no divideByZero).
            return (d128_signFlag(y)) ? D128_POS_INFINITY : d128_zero(false, 0);
        }
        return powZerFnz(y, ctxnull);
    }
    if (d128_isINF(x)) {
        if (d128_isINF(y)) { return powFnzInf(x, y); }
        return powInfFnz(y);
    }
    if (d128_isINF(y)) {
        return powFnzInf(x, y);
    }
    return powFnzFnz(x, y, rounding, ctxnull);
}

D128 d128_pow_tte(D128 x, D128 y) { return d128_pow_rnd_ctxnull(x, y, ROUND_TIES_TO_EVEN, NULL); }
D128 d128_pow_rnd(D128 x, D128 y, Round rnd) { return d128_pow_rnd_ctxnull(x, y, rnd, NULL); }
D128 d128_pow_ctx(D128 x, D128 y, Context *ctx) { return d128_pow_rnd_ctxnull(x, y, ctx->round, ctx); }

// SPDX-License-Identifier: MIT
#include "D128ArithFma.h"

#include <stddef.h> // NULL

#include "CalcBitLenDigitLen.h" // digitLen_int_256
#include "D128ArithAdd.h"    // d128_add_rnd_ctxnull, preferMinimumQExp_exact
#include "DivPow10.h"           // div_256_pow10_checked_q256res
#include "Finalize.h"           // finalize_256_ctxnull
#include "MulPow10.h"           // mulPow10_256_256
#include "Residue.h"            // residueSubtractionInverse
#include "Tier0.h"              // ushr_64_64
#include "U256.h"
#include "U256AddSub.h"         // add/sub_256_256x256, subAbs_d256swap_256x256, Diff256Swap
#include "U256Mul.h"            // mul_256_128x128
#include "Verify.h"

static int imin(int a, int b) { return (a < b) ? a : b; }
static int imax(int a, int b) { return (a > b) ? a : b; }
static bool u256IsZero(U256 v) { return (v.dw0 | v.dw1 | v.dw2 | v.dw3) == 0; }

static D128 fmaSlow_rnd_ctxnull(D128 x, D128 y, D128 a, U256 prod, Round rounding, Context *ctxnull);
static D128 fmaNanOperand_ctxnull(D128 x, D128 y, D128 a, Context *ctxnull);
static D128 fmaZeroProd_ctxnull(D128 x, D128 y, D128 a, Round rounding, Context *ctxnull);
static D128 fmaInfProdCtx(bool infSign, D128 a);
static D128 fmaFnzFnzZer_ctxnull(bool prodSign, int prodQ, U256 prod, D128 a, Round rounding,
                             Context *ctxnull);
static D128 addWideAndFinalize_rnd_ctxnull(bool prodSign, int prodQ, U256 prodCoeff, bool aSign,
                                       int aQ, U256 aCoeff, bool zeroSign, Round rounding,
                                       Context *ctxnull);
static D128 addWideAndFinalizeLikeSign_rnd_ctxnull(bool sign, int mQ, U256 mCoeff, int nQ,
                                               U256 nCoeff, Round rounding, Context *ctxnull);
static D128 addWideAndFinalizeUnlikeSign_rnd_ctxnull(bool mSign, int mQ, U256 mCoeff, bool nSign,
                                                 int nQ, U256 nCoeff, bool zeroSign,
                                                 Round rounding, Context *ctxnull);

D128 d128_fma_rnd_ctxnull(D128 x, D128 y, D128 a, Round rounding, Context *ctxnull) {
    U256 prod = mul_256_128x128(x.ubdLo64, d128_hi49(x), y.ubdLo64, d128_hi49(y));
    int prodQExp = (int)d128_qExp(x) + (int)d128_qExp(y);
    bool prodSignFlag = d128_signFlag(x) != d128_signFlag(y);
    // Fast path: product fits in 128 bits, exponent in range, x, y and a finite.
    // Then the product is exact as a D128 and product + a rounds exactly once.
    // x and y must be checked too: a special's qExp is an encoding code, and a
    // zero coefficient makes the product "fit", so the range test alone lets
    // Inf/NaN times a low-exponent zero through (CairoVectorsWorkOrder.md §3.2).
    if (((prod.dw3 | prod.dw2) == 0 && ushr_64_64(prod.dw1, 48) == 0)
        && prodQExp >= -6176 && prodQExp <= 6111
        && d128_isFIN(x) && d128_isFIN(y) && d128_isFIN(a)) {
        U128 lo = {.dw0 = prod.dw0, .dw1 = prod.dw1};
        D128 product = d128_fromSignQExpCoeff(prodSignFlag, prodQExp, lo);
        return d128_add_rnd_ctxnull(product, a, rounding, ctxnull);
    }
    return fmaSlow_rnd_ctxnull(x, y, a, prod, rounding, ctxnull);
}

D128 d128_fma_tte(D128 x, D128 y, D128 a) {
    return d128_fma_rnd_ctxnull(x, y, a, ROUND_TIES_TO_EVEN, NULL);
}

D128 d128_fma_rnd(D128 x, D128 y, D128 a, Round rnd) {
    return d128_fma_rnd_ctxnull(x, y, a, rnd, NULL);
}

D128 d128_fma_ctx(D128 x, D128 y, D128 a, Context *ctx) {
    return d128_fma_rnd_ctxnull(x, y, a, ctx->round, ctx);
}

static D128 fmaSlow_rnd_ctxnull(D128 x, D128 y, D128 a, U256 prod, Round rounding, Context *ctxnull) {
    if (d128_isNAN(x) || d128_isNAN(y) || d128_isNAN(a)) {
        return fmaNanOperand_ctxnull(x, y, a, ctxnull);
    }
    // a is INF (and not NaN). Result is a unless 0*INF or opposite-signed INF.
    if (d128_isINF(a)) {
        if ((d128_isZER(x) && d128_isINF(y)) || (d128_isINF(x) && d128_isZER(y))) {
            return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_MUL_ZERO_BY_INFINITY, D128_QNAN0);
        }
        if (d128_isINF(x) || d128_isINF(y)) {
            bool prodSign = d128_signFlag(x) != d128_signFlag(y);
            if (prodSign != d128_signFlag(a)) {
                return ctxSignalInvalidOperation_ctxnull(
                    ctxnull, INVALID_CAUSE_MAGNITUDE_SUBTRACTION_OF_INFINITIES, D128_QNAN0);
            }
        }
        return a;
    }
    // a is FIN past this point.
    if ((d128_isZER(x) && d128_isINF(y)) || (d128_isINF(x) && d128_isZER(y))) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_MUL_ZERO_BY_INFINITY, D128_QNAN0);
    }
    if (d128_isZER(x) || d128_isZER(y)) {
        return fmaZeroProd_ctxnull(x, y, a, rounding, ctxnull);
    }
    if (d128_isINF(x) || d128_isINF(y)) {
        bool prodSign = d128_signFlag(x) != d128_signFlag(y);
        return fmaInfProdCtx(prodSign, a);
    }
    // x, y both FNZ; a is FIN.
    bool prodSign = d128_signFlag(x) != d128_signFlag(y);
    int prodQ = (int)d128_qExp(x) + (int)d128_qExp(y);
    if (d128_isZER(a)) {
        return fmaFnzFnzZer_ctxnull(prodSign, prodQ, prod, a, rounding, ctxnull);
    }
    bool zeroSign = rounding == ROUND_TOWARD_NEGATIVE;
    U128 aCoeff128 = d128_u128(a);
    U256 aCoeff = {.dw0 = aCoeff128.dw0, .dw1 = aCoeff128.dw1, .dw2 = 0, .dw3 = 0};
    return addWideAndFinalize_rnd_ctxnull(prodSign, prodQ, prod, d128_signFlag(a),
                                      (int)d128_qExp(a), aCoeff, zeroSign, rounding, ctxnull);
}

// NaN propagation across three operands. sNaN priority: if any operand is
// sNaN, signal invalid-op and pick an sNaN to quiet; otherwise pick the
// first qNaN in (x, y, a) order. IEEE 754 also requires invalid-op to be
// raised if the product would have been 0*INF, even when a NaN is being
// propagated.
static D128 fmaNanOperand_ctxnull(D128 x, D128 y, D128 a, Context *ctxnull) {
    bool hasSNAN = d128_isSNAN(x) || d128_isSNAN(y) || d128_isSNAN(a);

    D128 pickedNaN;
    if (hasSNAN) {
        if (d128_isSNAN(x)) { pickedNaN = x; }
        else if (d128_isSNAN(y)) { pickedNaN = y; }
        else { pickedNaN = a; }
    } else {
        if (d128_isNAN(x)) { pickedNaN = x; }
        else if (d128_isNAN(y)) { pickedNaN = y; }
        else { pickedNaN = a; }
    }

    D128 quieted = d128_quieted(pickedNaN);

    if (hasSNAN) {
        return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_SNAN_OPERAND, quieted);
    }
    // No sNaN: if the NaN is only a AND the product is 0*INF, still signal.
    bool aIsTheOnlyNaN = !d128_isNAN(x) && !d128_isNAN(y) && d128_isNAN(a);
    if (aIsTheOnlyNaN) {
        if ((d128_isZER(x) && d128_isINF(y)) || (d128_isINF(x) && d128_isZER(y))) {
            return ctxSignalInvalidOperation_ctxnull(ctxnull, INVALID_CAUSE_MUL_ZERO_BY_INFINITY, quieted);
        }
    }
    return quieted;
}

// Product is zero (x or y is ZER, both finite). a is FIN. Determine the
// signed-zero or scaled-FNZ result per IEEE 754.
static D128 fmaZeroProd_ctxnull(D128 x, D128 y, D128 a, Round rounding, Context *ctxnull) {
    (void)ctxnull;
    bool prodSign = d128_signFlag(x) != d128_signFlag(y);
    int prodQ = (int)d128_qExp(x) + (int)d128_qExp(y);

    if (d128_isZER(a)) {
        bool fmaSign;
        if (prodSign == d128_signFlag(a)) {
            fmaSign = prodSign;
        } else {
            fmaSign = rounding == ROUND_TOWARD_NEGATIVE;
        }
        return d128_zero(fmaSign, imin(prodQ, (int)d128_qExp(a)));
    }
    if (prodQ < (int)d128_qExp(a)) {
        return preferMinimumQExp_exact(a, prodQ);
    }
    return a;
}

// Product is infinite. a is FIN. The product dominates; result is the
// signed infinity.
static D128 fmaInfProdCtx(bool infSign, D128 a) {
    verify("", !d128_isNAN(a) && d128_isFIN(a));
    return d128_infinity(infSign);
}

// FNZ * FNZ + (signed zero). Result equals the product with preferred-
// exponent rule: result qExp = min(prodQ, aQ) when achievable.
static D128 fmaFnzFnzZer_ctxnull(bool prodSign, int prodQ, U256 prod, D128 a, Round rounding,
                             Context *ctxnull) {
    // Round the product first (handles out-of-range exponent + > 34 digits); if
    // it stays FNZ, apply the preferred-exponent rule against a.
    D128 productD128 = finalize_256_ctxnull(prodSign, prodQ, prod, RESIDUE_EXACT, rounding, ctxnull);
    if (d128_isFIN(productD128) && !d128_isZER(productD128)) {
        return preferMinimumQExp_exact(productD128, d128_qExp(a));
    }
    return productD128;
}

// FMA_EXACT_ALIGN_DIGITS is how far the larger-exponent operand may be scaled up so
// that alignment is exact. If scaling m by the whole exponent gap keeps it within
// this many digits, m is scaled all the way, nothing is shifted off n, and
// finalize_256 does the one and only divide. Any bound up to 76 is correct (both
// aligned operands are then below 10^76, so their sum is below 2*10^76 < 2^256);
// 69 covers the product's 68 digits plus one, and measured the same as 71.
// Past it, m is scaled only toward the 34-digit result precision and n is shifted
// right with a residue, which keeps the far-addend case on finalize's 128-bit path.
static const int FMA_EXACT_ALIGN_DIGITS = 69;

static D128 addWideAndFinalize_rnd_ctxnull(bool prodSign, int prodQ, U256 prodCoeff, bool aSign,
                                       int aQ, U256 aCoeff, bool zeroSign, Round rounding,
                                       Context *ctxnull) {
    // m = side with larger qExp.
    bool mSign, nSign;
    int mQ, nQ;
    U256 mCoeff, nCoeff;
    if (prodQ >= aQ) {
        mSign = prodSign; mQ = prodQ; mCoeff = prodCoeff;
        nSign = aSign; nQ = aQ; nCoeff = aCoeff;
    } else {
        mSign = aSign; mQ = aQ; mCoeff = aCoeff;
        nSign = prodSign; nQ = prodQ; nCoeff = prodCoeff;
    }

    if (mSign == nSign) {
        return addWideAndFinalizeLikeSign_rnd_ctxnull(mSign, mQ, mCoeff, nQ, nCoeff, rounding, ctxnull);
    }
    return addWideAndFinalizeUnlikeSign_rnd_ctxnull(mSign, mQ, mCoeff, nSign, nQ, nCoeff, zeroSign,
                                                rounding, ctxnull);
}

// Like-sign path. Result magnitude is |m| + |n| >= |m|.
// shiftLeft cap = max(0, targetDigits - m.digitLen()). Truncated bits of n
// are at most half an ULP at qAlign, absorbed by residue.
static D128 addWideAndFinalizeLikeSign_rnd_ctxnull(bool sign, int mQ, U256 mCoeff, int nQ,
                                               U256 nCoeff, Round rounding, Context *ctxnull) {
    int qDelta = mQ - nQ;
    verify("", qDelta >= 0);

    int mDigitLen = digitLen_int_256(mCoeff.dw0, mCoeff.dw1, mCoeff.dw2, mCoeff.dw3);
    int shiftLeft = qDelta;
    if (qDelta > FMA_EXACT_ALIGN_DIGITS - mDigitLen) {
        shiftLeft = imin(qDelta, imax(0, 34 - mDigitLen));
    }

    U256 mAligned = (shiftLeft == 0)
                        ? mCoeff
                        : mulPow10_256_256(mCoeff.dw0, mCoeff.dw1, mCoeff.dw2, mCoeff.dw3, shiftLeft);
    int qAlign = mQ - shiftLeft;
    int gap = qAlign - nQ;
    verify("", gap >= 0);

    Quot256Residue qr = div_256_pow10_checked_q256res(nCoeff, gap);
    U256 nAligned = {.dw0 = qr.quotDw0, .dw1 = qr.quotDw1, .dw2 = qr.quotDw2, .dw3 = qr.quotDw3};
    Residue residue = qr.residue;
    U256 coeffSum = add_256_256x256(mAligned.dw0, mAligned.dw1, mAligned.dw2, mAligned.dw3,
                                    nAligned.dw0, nAligned.dw1, nAligned.dw2, nAligned.dw3);
    return finalize_256_ctxnull(sign, qAlign, coeffSum, residue, rounding, ctxnull);
}

static D128 addWideAndFinalizeUnlikeSign_rnd_ctxnull(bool mSign, int mQ, U256 mCoeff, bool nSign,
                                                 int nQ, U256 nCoeff, bool zeroSign,
                                                 Round rounding, Context *ctxnull) {
    int qDelta = mQ - nQ;
    verify("", qDelta >= 0);

    int mDigitLen = digitLen_int_256(mCoeff.dw0, mCoeff.dw1, mCoeff.dw2, mCoeff.dw3);
    int shiftLeft = qDelta;
    if (qDelta > FMA_EXACT_ALIGN_DIGITS - mDigitLen) {
        int nDigitLen = digitLen_int_256(nCoeff.dw0, nCoeff.dw1, nCoeff.dw2, nCoeff.dw3);
        int maxCancellation = imin(mDigitLen, nDigitLen);
        int guardDigit = 1;
        shiftLeft = imin(qDelta, imax(0, 34 + maxCancellation + guardDigit - mDigitLen));
    }

    U256 mAligned = (shiftLeft == 0)
                        ? mCoeff
                        : mulPow10_256_256(mCoeff.dw0, mCoeff.dw1, mCoeff.dw2, mCoeff.dw3, shiftLeft);
    int qAlign = mQ - shiftLeft;
    int gap = qAlign - nQ;
    verify("", gap >= 0);

    Quot256Residue qr = div_256_pow10_checked_q256res(nCoeff, gap);
    U256 nAligned = {.dw0 = qr.quotDw0, .dw1 = qr.quotDw1, .dw2 = qr.quotDw2, .dw3 = qr.quotDw3};
    Residue residue = qr.residue;

    Diff256Swap ds = subAbs_d256swap_256x256(mAligned.dw0, mAligned.dw1, mAligned.dw2, mAligned.dw3,
                                             nAligned.dw0, nAligned.dw1, nAligned.dw2, nAligned.dw3);
    U256 diff = {.dw0 = ds.diffDw0, .dw1 = ds.diffDw1, .dw2 = ds.diffDw2, .dw3 = ds.diffDw3};
    if (u256IsZero(diff) && residue == RESIDUE_EXACT) {
        return d128_zero(zeroSign, qAlign);
    }
    if (ds.swap) {
        // |n| > |m|. Result takes n's sign; m is exact, no inversion.
        return finalize_256_ctxnull(nSign, qAlign, diff, residue, rounding, ctxnull);
    }
    // |m| >= |n|. Result takes m's sign; n's residue inverts.
    if (residue == RESIDUE_EXACT) {
        return finalize_256_ctxnull(mSign, qAlign, diff, RESIDUE_EXACT, rounding, ctxnull);
    }
    U256 diffMinus1 = sub_256_256x256(diff.dw0, diff.dw1, diff.dw2, diff.dw3, 1, 0, 0, 0);
    return finalize_256_ctxnull(mSign, qAlign, diffMinus1, residueSubtractionInverse(residue),
                            rounding, ctxnull);
}

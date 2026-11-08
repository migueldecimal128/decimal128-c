// SPDX-License-Identifier: MIT
#include "D38Fma.h"

#include "CalcBitLenDigitLen.h" // digitLen_int_256
#include "D38Finalize.h"        // d38_finalize_256
#include "DivPow10.h"           // div_256_pow10_checked_q256res
#include "MulPow10.h"           // mulPow10_256_256
#include "Residue.h"            // residueSubtractionInverse
#include "U128Arith.h"          // isZero_bool_128
#include "U256AddSub.h"         // add/sub_256_256x256, subAbs_d256swap_256x256, Diff256Swap
#include "U256Mul.h"            // mul_256_128x128
#include "Verify.h"

static int imin(int a, int b) { return (a < b) ? a : b; }
static int imax(int a, int b) { return (a > b) ? a : b; }
static bool u256IsZero(U256 v) { return (v.dw0 | v.dw1 | v.dw2 | v.dw3) == 0; }

// D38_EXACT_ALIGN_DIGITS bounds how far m may be scaled up so that alignment is exact.
// Both operands are then below 10^76 (callers pass at most 76-digit coefficients),
// so their sum is below 2*10^76 < 2^256.
static const int D38_EXACT_ALIGN_DIGITS = 76;

// |m| + |n| >= |m|, no cancellation. If scaling m by the whole exponent gap keeps it
// within D38_EXACT_ALIGN_DIGITS, the alignment is exact and d38_finalize_256 does the
// only divide. Otherwise m is scaled toward 38 digits and n is aligned down (its
// truncated tail captured as residue).
static D38 d38_addWideLikeSign(bool sign, int mQ, U256 mCoeff, int nQ, U256 nCoeff) {
    int qDelta = mQ - nQ;
    verify("", qDelta >= 0);
    int mDigitLen = digitLen_int_256(mCoeff.dw0, mCoeff.dw1, mCoeff.dw2, mCoeff.dw3);
    int shiftLeft = qDelta;
    if (qDelta > D38_EXACT_ALIGN_DIGITS - mDigitLen) {
        shiftLeft = imin(qDelta, imax(0, 38 - mDigitLen));
    }

    U256 mAligned = (shiftLeft == 0)
                        ? mCoeff
                        : mulPow10_256_256(mCoeff.dw0, mCoeff.dw1, mCoeff.dw2, mCoeff.dw3, shiftLeft);
    int qAlign = mQ - shiftLeft;
    int gap = qAlign - nQ;
    verify("", gap >= 0);

    Quot256Residue qr = div_256_pow10_checked_q256res(nCoeff, gap);
    U256 nAligned = {.dw0 = qr.quotDw0, .dw1 = qr.quotDw1, .dw2 = qr.quotDw2, .dw3 = qr.quotDw3};
    U256 coeffSum = add_256_256x256(mAligned.dw0, mAligned.dw1, mAligned.dw2, mAligned.dw3,
                                    nAligned.dw0, nAligned.dw1, nAligned.dw2, nAligned.dw3);
    return d38_finalize_256(sign, qAlign, coeffSum, qr.residue);
}

static D38 d38_addWideUnlikeSign(bool mSign, int mQ, U256 mCoeff, bool nSign, int nQ, U256 nCoeff) {
    int qDelta = mQ - nQ;
    verify("", qDelta >= 0);
    int mDigitLen = digitLen_int_256(mCoeff.dw0, mCoeff.dw1, mCoeff.dw2, mCoeff.dw3);
    // Shift m left as far as U256 capacity (77 digits) allows -> exact when
    // cancellation can matter.
    int headroom = imax(0, 77 - mDigitLen);
    int shiftLeft = imin(qDelta, headroom);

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
        return D38_ZERO;
    }
    if (ds.swap) {
        // |n| > |m|: result takes n's sign; m was exact, no inversion.
        return d38_finalize_256(nSign, qAlign, diff, residue);
    }
    // |m| >= |n|: result takes m's sign; a non-exact n-residue means diff is one
    // ULP too large by a sub-ULP amount -- decrement and invert the residue.
    if (residue == RESIDUE_EXACT) {
        return d38_finalize_256(mSign, qAlign, diff, RESIDUE_EXACT);
    }
    U256 dec = sub_256_256x256(diff.dw0, diff.dw1, diff.dw2, diff.dw3, 1, 0, 0, 0);
    return d38_finalize_256(mSign, qAlign, dec, residueSubtractionInverse(residue));
}

D38 d38_addWide(bool prodSign, int prodQ, U256 prodCoeff, bool cSign, int cQ, U256 cCoeff) {
    // m = side with the larger qExp; n = the other.
    bool mSign, nSign;
    int mQ, nQ;
    U256 mCoeff, nCoeff;
    if (prodQ >= cQ) {
        mSign = prodSign; mQ = prodQ; mCoeff = prodCoeff;
        nSign = cSign; nQ = cQ; nCoeff = cCoeff;
    } else {
        mSign = cSign; mQ = cQ; mCoeff = cCoeff;
        nSign = prodSign; nQ = prodQ; nCoeff = prodCoeff;
    }
    if (mSign == nSign) {
        return d38_addWideLikeSign(mSign, mQ, mCoeff, nQ, nCoeff);
    }
    return d38_addWideUnlikeSign(mSign, mQ, mCoeff, nSign, nQ, nCoeff);
}

D38 d38_fma(D38 x, D38 y, D38 c) {
    U256 prod = mul_256_128x128(x.coeffLo64, x.coeffHi64, y.coeffLo64, y.coeffHi64);
    if (isZero_bool_128(prod.dw0 | prod.dw1, prod.dw2 | prod.dw3)) {
        return c; // x*y == 0 -> result is exactly c
    }
    bool prodSign = d38_signFlag(x) != d38_signFlag(y);
    int prodQ = d38_qExp(x) + d38_qExp(y);
    if (d38_isZero(c)) {
        return d38_finalize_256(prodSign, prodQ, prod, RESIDUE_EXACT);
    }
    U256 cCoeff = {.dw0 = c.coeffLo64, .dw1 = c.coeffHi64, .dw2 = 0, .dw3 = 0};
    return d38_addWide(prodSign, prodQ, prod, d38_signFlag(c), d38_qExp(c), cCoeff);
}

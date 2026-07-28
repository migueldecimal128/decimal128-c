// SPDX-License-Identifier: MIT
#include "D128ArithAdd.h"

#include "CalcBitLenDigitLen.h"
#include "D128ArithCompare.h" // cmpMagFnzFnz
#include "DivPow10.h"          // div_128_pow10_checked_q128res
#include "Finalize.h"          // finalize_128_ctxnull, isCanonical34_128
#include "MulPow10.h"
#include "PrimitiveTables.h"   // pow10 surface, fromLoHi, isLt_pow10_34
#include "Residue.h"           // residueSubtractionInverse
#include "U128Arith.h"         // add/sub/isZero/subAbs/Diff128Swap
#include "Verify.h"

static int imin(int a, int b) { return (a < b) ? a : b; }
static int imax(int a, int b) { return (a > b) ? a : b; }

// Forward declarations of the file-private helpers.
static D128 addFnzFnzUnalignedLikeSign_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
static D128 addFnzFnzUnalignedUnlikeSign_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull);
static D128 addNonFinite_rnd_ctxnull(D128 x, D128 y, Context *ctxnull);
static D128 subMagUnalignedFnzFnz_rnd_ctxnull(bool zSign, D128 m, D128 s, Round rounding,
                                          Context *ctxnull);

// MARK: - Add

// Cold path (declared in D128ArithAdd.h; the fast entry + _tte/_rnd/_ctx
// wrappers are PRIM_ALWAYS_INLINE there). Non-finite, zero, and general
// (aligned/unaligned Fnz+Fnz) cases.
PRIM_NOINLINE D128 d128_add_slow_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    // Aligned unlike-sign magnitude subtraction, hoisted ahead of the cold
    // ladder. hi49Sum fitting in 48 bits proves BOTH operands finite (nonfinite
    // coefficients are >= 10^34, whose bit 48 is set), and the sole caller is
    // the inline fast path, which consumed every aligned like-sign pair with
    // this property -- so the signs differ here. Both coefficients are canonical
    // and unscaled, so the difference is < 10^34 and packs raw; swapped means
    // |x| < |y|, and the result takes the larger magnitude's sign. Mirror of
    // the subtract fast path's subAbs arm.
    int64_t xHi49 = d128_hi49(x);
    int64_t yHi49 = d128_hi49(y);
    int64_t hi49Sum = xHi49 + yHi49;
    if (ushr_64_64(hi49Sum, 48) == 0 && d128_qExp(x) == d128_qExp(y)) {
        verify("", d128_signFlag(x) != d128_signFlag(y));
        Diff128Swap ds = subAbs_d128swap_128x128(x.ubdLo64, xHi49, y.ubdLo64, yHi49);
        if (isZero_bool_128(ds.diffDw0, ds.diffDw1)) {
            return d128_zero(rounding == ROUND_TOWARD_NEGATIVE, d128_qExp(x));
        }
        int64_t resultQExpAndSignBit = d128_qExpAndSignBit(x) ^ ((ds.swap) ? 1 : 0);
        return d128_fromPackedQExpCoeff(resultQExpAndSignBit,
                                        fromLoHi_128_64x64(ds.diffDw0, ds.diffDw1));
    }
    if (d128_isNonFinite(x) || d128_isNonFinite(y)) {
        return addNonFinite_rnd_ctxnull(x, y, ctxnull);
    }
    if (d128_isZER(x)) {
        if (d128_isZER(y)) {
            bool resultSign =
                (d128_signFlag(x) && d128_signFlag(y))
                || (d128_signFlag(x) != d128_signFlag(y) && rounding == ROUND_TOWARD_NEGATIVE);
            return d128_zero(resultSign, imin(d128_qExp(x), d128_qExp(y)));
        }
        return preferMinimumQExp_exact(y, d128_qExp(x));
    }
    if (d128_isZER(y)) {
        return preferMinimumQExp_exact(x, d128_qExp(y));
    }
    return addFnzFnz_rnd_ctxnull(x, y, rounding, ctxnull);
}

D128 addFnzFnz_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    int qAligned = imin(d128_qExp(x), d128_qExp(y));
    int absXShift = d128_qExp(x) - qAligned; // one of these is zero
    int absYShift = d128_qExp(y) - qAligned;
    if (absXShift + absYShift <= 4) {
        // Exponents nearly aligned: align without overflowing 128 bits.
        U128 xCoeffAligned = absXShift == (0) ? d128_u128(x) : mulPow10_128_128(x.ubdLo64, d128_hi49(x), absXShift);
        U128 yCoeffAligned = absYShift == (0) ? d128_u128(y) : mulPow10_128_128(y.ubdLo64, d128_hi49(y), absYShift);

        bool resultSign;
        U128 resultCoeff;
        if (d128_signFlag(x) == d128_signFlag(y)) {
            resultSign = d128_signFlag(x);
            resultCoeff = add_128_128x128(xCoeffAligned.dw0, xCoeffAligned.dw1,
                                          yCoeffAligned.dw0, yCoeffAligned.dw1);
        } else {
            // Aligned coefficients, opposite signs: |x| - |y|; swap means
            // |x| < |y|.
            Diff128Swap ds = subAbs_d128swap_128x128(xCoeffAligned.dw0, xCoeffAligned.dw1,
                                                     yCoeffAligned.dw0, yCoeffAligned.dw1);
            if (isZero_bool_128(ds.diffDw0, ds.diffDw1)) {
                return d128_zero(rounding == ROUND_TOWARD_NEGATIVE, qAligned);
            }
            resultSign = d128_signFlag(x) != ds.swap;
            resultCoeff = fromLoHi_128_64x64(ds.diffDw0, ds.diffDw1);
        }
        if (isLt_pow10_34_bool_128(resultCoeff.dw0, resultCoeff.dw1)) {
            return d128_fromSignQExpCoeff(resultSign, qAligned, resultCoeff);
        }
        return finalize_128_ctxnull(resultSign, qAligned, resultCoeff, RESIDUE_EXACT, rounding, ctxnull);
    }
    if (d128_signFlag(x) == d128_signFlag(y)) {
        return addFnzFnzUnalignedLikeSign_rnd_ctxnull(x, y, rounding, ctxnull);
    } else {
        return addFnzFnzUnalignedUnlikeSign_rnd_ctxnull(x, y, rounding, ctxnull);
    }
}

// MARK: - Unaligned helpers

static D128 addFnzFnzUnalignedLikeSign_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    int xQ = d128_qExp(x);
    int yQ = d128_qExp(y);
    verify("", xQ != yQ);
    verify("", d128_signFlag(x) == d128_signFlag(y));

    D128 m, n;
    int mQ, nQ;
    if (xQ > yQ) {
        m = x;
        n = y;
        mQ = xQ;
        nQ = yQ;
    } else {
        m = y;
        n = x;
        mQ = yQ;
        nQ = xQ;
    }
    int mDigitLen = d128_digitLen(m);
    int qDelta = mQ - nQ;
    verify("", qDelta > 0);
    int headroom = 34 - mDigitLen;
    int shiftLeft = imin(imax(headroom, 0), qDelta);
    U128 zCoeff = shiftLeft == (0) ? d128_u128(m) : mulPow10_128_128(m.ubdLo64, d128_hi49(m), shiftLeft);
    int qAlign = mQ - shiftLeft;
    int shiftRight = qAlign - nQ;
    // MQ FAST TAIL: gap fully absorbed into m's headroom (shiftRight == 0), so n
    // already sits at the result scale and, being the same sign, its coefficient
    // simply adds. The sum is EXACT: skip the div-by-zero and residue finalize.
    if (shiftRight == 0) {
        U128 nCoeff = d128_u128(n);
        U128 sum = add_128_128x128(zCoeff.dw0, zCoeff.dw1, nCoeff.dw0, nCoeff.dw1);
        if (isLt_pow10_34_bool_128(sum.dw0, sum.dw1)) {
            return d128_fromSignQExpCoeff(d128_signFlag(m), qAlign, sum);
        }
        return finalize_128_ctxnull(d128_signFlag(m), qAlign, sum, RESIDUE_EXACT, rounding, ctxnull);
    }
    // Fully Swamped fast path: n lies strictly below the result's least-
    // significant digit (shiftRight > digitLen(n)), so its whole value is a
    // strictly-less-than-half sticky residue and adds nothing to the coefficient.
    // This is the dominant (~95%) far case; skip the wide divide and the add.
    // Output is identical to the divide path, which returns quot=0 / RESIDUE_LT_HALF.
    // (Borderline Swamped -- shiftRight == digitLen(n) -- is NOT taken here: its
    // residue is leading-digit-derived, so it falls through to the divide path.)
    if (shiftRight >= 35 || shiftRight > d128_digitLen(n)) {
        // zCoeff is m filled to <= 34 digits (< 10^34, nonzero); take the
        // specialized no-trim Fully Swamped entry. The discarded n is strictly
        // less than half a ULP, so the residue is LT_HALF.
        return finalizeSwampedFnz_128_ctxnull(d128_signFlag(m), qAlign, zCoeff, RESIDUE_LT_HALF,
                                          rounding, ctxnull);
    }
    Quot128Residue qr = div_128_pow10_checked_q128res(d128_u128(n), shiftRight);
    U128 q = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = qr.residue;
    zCoeff = add_128_128x128(zCoeff.dw0, zCoeff.dw1, q.dw0, q.dw1);
    return finalizeAddSubFnz_128_ctxnull(d128_signFlag(m), qAlign, zCoeff, residue, rounding, ctxnull);
}

static D128 addFnzFnzUnalignedUnlikeSign_rnd_ctxnull(D128 x, D128 y, Round rounding, Context *ctxnull) {
    verify("", d128_qExp(x) != d128_qExp(y));
    verify("", d128_signFlag(x) != d128_signFlag(y));
    int cmp = cmpMagFnzFnz(x, y);
    if (cmp > 0) {
        return subMagUnalignedFnzFnz_rnd_ctxnull(d128_signFlag(x), x, y, rounding, ctxnull);
    } else if (cmp < 0) {
        return subMagUnalignedFnzFnz_rnd_ctxnull(d128_signFlag(y), y, x, rounding, ctxnull);
    } else {
        return d128_zero(rounding == ROUND_TOWARD_NEGATIVE, imin(d128_qExp(x), d128_qExp(y)));
    }
}

static D128 addNonFinite_rnd_ctxnull(D128 x, D128 y, Context *ctxnull) {
    if (d128_isNAN(x) || d128_isNAN(y)) {
        return ctxNanOperand2_ctxnull(ctxnull, x, y);
    }
    // at least one is infinite
    verify("", d128_isINF(x) || d128_isINF(y));
    if (d128_isFIN(x)) { return y; }
    if (d128_isFIN(y)) { return x; }
    if (d128_signFlag(x) == d128_signFlag(y)) { return x; }
    return ctxSignalInvalidOperationQNan(ctxnull, INVALID_CAUSE_MAGNITUDE_SUBTRACTION_OF_INFINITIES);
}

// MARK: - Shared helpers

D128 preferMinimumQExp_exact(D128 x, int otherExp) {
    bool xSign = d128_signFlag(x);
    int xQ = d128_qExp(x);
    U128 xCoeff = d128_u128(x);
    int delta = xQ - otherExp;
    if (delta <= 0) {
        return x;
    }
    int headroom = imax(0, 34 - d128_digitLen(x));
    if (headroom == 0) {
        return x;
    }
    int expRoom = xQ + 6176;
    int shiftLeft = imin(imin(headroom, delta), expRoom);
    U128 zCoeff = shiftLeft == (0) ? xCoeff : mulPow10_128_128(xCoeff.dw0, xCoeff.dw1, shiftLeft);
    int zQ = xQ - shiftLeft;
    verify("", isCanonical34_128(zQ, zCoeff));
    return d128_fromSignQExpCoeff(xSign, zQ, zCoeff);
}

static D128 subMagUnalignedFnzFnz_rnd_ctxnull(bool zSign, D128 m, D128 s, Round rounding,
                                          Context *ctxnull) {
    verify("", d128_isFNZ(m) && d128_isFNZ(s));
    verify("", d128_qExp(m) != d128_qExp(s));
    verify("", cmpMagFnzFnz(m, s) > 0);
    int mQ = d128_qExp(m);
    U128 mCoeff = d128_u128(m);
    int mDigitLen = digitLen_int_128(mCoeff.dw0, mCoeff.dw1);
    int sQ = d128_qExp(s);
    U128 sCoeff = d128_u128(s);
    int sDigitLen = -1;
    int gap = mQ - sQ;
    if (gap < 0) {
        // |m| > |s| but qExp(m) < qExp(s): m's coefficient is the larger one.
        // Scale s up and subtract.
        U128 prod = mulPow10_128_128(sCoeff.dw0, sCoeff.dw1, -gap);
        U128 diff = sub_128_128x128(mCoeff.dw0, mCoeff.dw1, prod.dw0, prod.dw1);
        return finalize_128_ctxnull(zSign, mQ, diff, RESIDUE_EXACT, rounding, ctxnull);
    }
    verify("", mDigitLen <= 34);

    int headroom = 34 - mDigitLen;
    // MQ FAST TAIL (magnitude subtraction): gap fully absorbed into m's headroom
    // (gap <= headroom), so s already sits at the result scale and m*10^gap - s is
    // EXACT -- no guard digit, no divide, no residue. diff < 10^34 because |m| > |s|
    // and m*10^gap has <= 34 digits; result exponent sQ is the preferred (minimum)
    // exponent for an exact subtraction.
    if (gap <= headroom) {
        U128 mScaled = mulPow10_128_128(mCoeff.dw0, mCoeff.dw1, gap);
        U128 diff = sub_128_128x128(mScaled.dw0, mScaled.dw1, sCoeff.dw0, sCoeff.dw1);
        if (isLt_pow10_34_bool_128(diff.dw0, diff.dw1)) {
            return d128_fromSignQExpCoeff(zSign, sQ, diff);
        }
        return finalize_128_ctxnull(zSign, sQ, diff, RESIDUE_EXACT, rounding, ctxnull);
    }

    // Fully + Borderline Swamped fast path, at 34-digit (headroom) scale. s lies at
    // or below the result's least-significant digit, contributing only a sub-ULP
    // residue (quot = 0): the result is m filled to 34 digits, minus a borrow for
    // the subtracted residue. No guard, no divide, no trim.
    //   - Fully Swamped (shiftS34 > sDigitLen): residue strictly LT_HALF.
    //   - Borderline    (shiftS34 == sDigitLen): residue is leading-digit-derived.
    // EXCEPTION: when m filled to 34 digits is exactly 10^33, the borrow drops a
    // digit and the exact result needs a finer exponent the 34-digit alignment
    // cannot represent (e.g. 1 - 77e-36 -> 34 nines one decade finer). That case
    // alone routes to the guard path below.
    int shiftM34 = imin(gap, headroom);
    int qAlign34 = mQ - shiftM34;
    int shiftS34 = qAlign34 - sQ;
    bool isSwamped = (shiftS34 >= 35);
    if (!isSwamped) {
        sDigitLen = digitLen_int_128(sCoeff.dw0, sCoeff.dw1);
        isSwamped = (shiftS34 >= sDigitLen);
    }
    if (isSwamped) {
        U128 mScaled = shiftM34 == (0) ? mCoeff : mulPow10_128_128(mCoeff.dw0, mCoeff.dw1, shiftM34);
        if (cmp_int_128x128_pow10(mScaled.dw0, mScaled.dw1, 33) != 0) { // not 10^33
            Residue raw;
            if (shiftS34 >= 35 || shiftS34 > sDigitLen) {
                raw = RESIDUE_LT_HALF;
            } else {
                raw = residueFromDecadeWithDigitLen_128(sCoeff.dw0, sCoeff.dw1, sDigitLen);
            }
            U128 z = sub_128_128x128(mScaled.dw0, mScaled.dw1, 1, 0);
            return finalizeSwampedFnz_128_ctxnull(zSign, qAlign34, z,
                                              residueSubtractionInverse(raw), rounding, ctxnull);
        }
        // mScaled == 10^33: fall through to the guard path.
    }

    // Power-of-ten swamped (the 10^33 exception) and partial overlap: keep the
    // guard digit. Partial can cancel leading digits; the 10^33 case needs the
    // finer exponent the guard provides.
    int headroomWithGuard = 1 + headroom; // standard with guard
    int shiftMLeft = imin(gap, headroomWithGuard);

    int qAlign = mQ - shiftMLeft;
    int shiftSRight = qAlign - sQ;
    verify("", shiftSRight >= 0);

    U128 zCoeff = mulPow10_128_128(mCoeff.dw0, mCoeff.dw1, shiftMLeft);
    // Fully Swamped fast path (at guard scale): s lies strictly below the result's
    // least-significant digit (shiftSRight > sDigitLen), so quot = 0 and the whole
    // of s is a strictly-less-than-half residue. The subtraction borrow inverts it
    // to strictly-greater-than-half with a -1 on the coefficient; finalizeAddSubFnz
    // trims the guard digit. (Borderline Swamped, ==, falls through to the divide.)
    if (sDigitLen == -1) {
        sDigitLen = digitLen_int_128(sCoeff.dw0, sCoeff.dw1);
    }
    if (shiftSRight > sDigitLen) {
        U128 z = sub_128_128x128(zCoeff.dw0, zCoeff.dw1, 1, 0);
        return finalizeAddSubFnz_128_ctxnull(zSign, qAlign, z,
                                         residueSubtractionInverse(RESIDUE_LT_HALF),
                                         rounding, ctxnull);
    }
    Quot128Residue qr = div_128_pow10_checked_q128res(sCoeff, shiftSRight);
    U128 t = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue rawResidue = qr.residue;
    zCoeff = sub_128_128x128(zCoeff.dw0, zCoeff.dw1, t.dw0, t.dw1);
    Residue residue;
    if (rawResidue == RESIDUE_EXACT) {
        residue = RESIDUE_EXACT;
    } else {
        residue = residueSubtractionInverse(rawResidue);
        zCoeff = sub_128_128x128(zCoeff.dw0, zCoeff.dw1, 1, 0);
    }
    return finalizeAddSubFnz_128_ctxnull(zSign, qAlign, zCoeff, residue, rounding, ctxnull);
}

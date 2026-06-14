// SPDX-License-Identifier: MIT
#include "D38AddSub.h"

#include "CalcBitLenDigitLen.h" // digitLen_int_128
#include "D38Compare.h"         // cmpMagD38
#include "D38Finalize.h"        // finalize38_128/256
#include "MulPow10.h"           // mulPow10_128_128, mulPow10_256_128
#include "PrimitiveTables.h"    // pow10_128_dw0/Dw1
#include "Residue.h"            // residueFromDecadeWithDigitLen_128, residueSubtractionInverse
#include "U128Arith.h"          // add/sub/cmp/isZero/subAbs/fromLoHi
#include "U256AddSub.h"         // sub_256_256x256
#include "DivPow10.h"           // div_128_pow10_q128res
#include "Verify.h"

static int imin(int a, int b) { return a < b ? a : b; }

static D38 addAlignedLikeSign(D38 x, D38 y) {
    U128 sum = add_128_128x128(x.coeffLo64, x.coeffHi64, y.coeffLo64, y.coeffHi64);
    if (cmp_int_128x128(sum.dw0, sum.dw1, pow10_128_dw0(38), pow10_128_dw1(38)) < 0) {
        return d38_fromQExpAndSignBit_64x64(x.qExpAndSignBit, sum.dw0, sum.dw1);
    }
    return finalize38_128(d38_signFlag(x), d38_qExp(x), sum, RESIDUE_EXACT);
}

static D38 addAlignedUnlikeSign(D38 x, D38 y) {
    verify("", d38_qExp(x) == d38_qExp(y));
    verify("", d38_signFlag(x) != d38_signFlag(y));
    Diff128Swap ds = subAbs_d128swap_128x128(x.coeffLo64, x.coeffHi64, y.coeffLo64, y.coeffHi64);
    if (isZero_bool_128(ds.diffDw0, ds.diffDw1)) {
        return D38_ZERO;
    }
    // swapped means |x| < |y|: flip the sign.
    return d38_fromQExpAndSignBit_64x64(x.qExpAndSignBit ^ (ds.swap ? 1 : 0), ds.diffDw0, ds.diffDw1);
}

static D38 addUnalignedLikeSign(D38 x, D38 y) {
    verify("", d38_digitLen(x) <= 38 && d38_digitLen(y) <= 38);
    verify("", d38_qExp(x) != d38_qExp(y));
    verify("", d38_signFlag(x) == d38_signFlag(y));

    D38 m, n;
    if (d38_qExp(x) > d38_qExp(y)) {
        m = x;
        n = y;
    } else {
        m = y;
        n = x;
    }
    int mQ = d38_qExp(m);
    int nQ = d38_qExp(n);
    int mDigitLen = d38_digitLen(m);
    int nDigitLen = d38_digitLen(n);
    int qDelta = mQ - nQ;
    verify("", qDelta > 0);
    int headroom = 38 - mDigitLen;
    int shiftLeft = imin(headroom, qDelta);
    U128 zU128 = mulPow10_128_128(m.coeffLo64, m.coeffHi64, shiftLeft);
    int qAlign = mQ - shiftLeft;
    int shiftRight = qAlign - nQ;
    Residue residue;
    if (shiftRight == 0) {
        verify("", shiftLeft > 0);
        zU128 = add_128_128x128(zU128.dw0, zU128.dw1, n.coeffLo64, n.coeffHi64);
        residue = RESIDUE_EXACT;
    } else if (shiftRight > nDigitLen) {
        residue = d38_isZero(n) ? RESIDUE_EXACT : RESIDUE_LT_HALF;
    } else if (shiftRight == nDigitLen) {
        U128 nU128 = d38_u128(n);
        residue = residueFromDecadeWithDigitLen_128(nU128.dw0, nU128.dw1, nDigitLen);
    } else {
        Quot128Residue qr = div_128_pow10_q128res(d38_u128(n), shiftRight);
        U128 q = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        residue = qr.residue;
        zU128 = add_128_128x128(zU128.dw0, zU128.dw1, q.dw0, q.dw1);
    }
    return finalize38_128(d38_signFlag(m), qAlign, zU128, residue);
}

static D38 subMagUnalignedFnzFnz(bool zSign, D38 m, D38 s) {
    verify("", d38_qExp(m) != d38_qExp(s));
    verify("", cmpMagD38(m, s) > 0);
    int mQ = d38_qExp(m);
    U128 mU128 = d38_u128(m);
    int mDigitLen = digitLen_int_128(mU128.dw0, mU128.dw1);
    int sQ = d38_qExp(s);
    U128 sU128 = d38_u128(s);
    int sDigitLen = digitLen_int_128(sU128.dw0, sU128.dw1);
    int gap = mQ - sQ;

    if (gap < 0) {
        // |m| > |s| but qExp(m) < qExp(s): scale s up to m's qExp in U256.
        U256 sScaled = mulPow10_256_128(sU128.dw0, sU128.dw1, -gap);
        U256 diff = sub_256_256x256(mU128.dw0, mU128.dw1, 0, 0,
                                    sScaled.dw0, sScaled.dw1, sScaled.dw2, sScaled.dw3);
        verify("", isZero_bool_128(diff.dw2, diff.dw3));
        verify("", cmp_int_128x128(diff.dw0, diff.dw1, pow10_128_dw0(38), pow10_128_dw1(38)) < 0);
        U128 lo = {.dw0 = diff.dw0, .dw1 = diff.dw1};
        return d38_fromSignQExp(zSign, mQ, lo);
    }

    verify("", mDigitLen <= 38);
    verify("", sDigitLen <= 38);
    int headroomWithGuard = 1 + 38 - mDigitLen;
    int shiftMLeft = imin(gap, headroomWithGuard);
    U256 zCoeff = mulPow10_256_128(mU128.dw0, mU128.dw1, shiftMLeft);

    int qAlign = mQ - shiftMLeft;
    int shiftSRight = qAlign - sQ;
    verify("", shiftSRight >= 0);

    Residue residue;
    if (shiftSRight == 0) {
        zCoeff = sub_256_256x256(zCoeff.dw0, zCoeff.dw1, zCoeff.dw2, zCoeff.dw3,
                                 sU128.dw0, sU128.dw1, 0, 0);
        residue = RESIDUE_EXACT;
    } else if (shiftSRight >= sDigitLen) {
        if (shiftSRight > sDigitLen) {
            residue = RESIDUE_GT_HALF;
        } else {
            residue = residueSubtractionInverse(
                residueFromDecadeWithDigitLen_128(sU128.dw0, sU128.dw1, sDigitLen));
        }
        verify("", residue != RESIDUE_EXACT);
        zCoeff = sub_256_256x256(zCoeff.dw0, zCoeff.dw1, zCoeff.dw2, zCoeff.dw3, 1, 0, 0, 0);
    } else {
        Quot128Residue qr = div_128_pow10_q128res(sU128, shiftSRight);
        U128 t = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        Residue residueT = qr.residue;
        zCoeff = sub_256_256x256(zCoeff.dw0, zCoeff.dw1, zCoeff.dw2, zCoeff.dw3,
                                 t.dw0, t.dw1, 0, 0);
        residue = residueSubtractionInverse(residueT);
        if (residueT != RESIDUE_EXACT) {
            zCoeff = sub_256_256x256(zCoeff.dw0, zCoeff.dw1, zCoeff.dw2, zCoeff.dw3, 1, 0, 0, 0);
        }
    }
    return finalize38_256(zSign, qAlign, zCoeff, residue);
}

static D38 addUnalignedUnlikeSign(D38 x, D38 y) {
    verify("", d38_qExp(x) != d38_qExp(y));
    verify("", d38_signFlag(x) != d38_signFlag(y));
    int cmp = cmpMagD38(x, y);
    if (cmp > 0) {
        return subMagUnalignedFnzFnz(d38_signFlag(x), x, y);
    } else if (cmp < 0) {
        return subMagUnalignedFnzFnz(d38_signFlag(y), y, x);
    }
    return D38_ZERO;
}

D38 d38_add(D38 x, D38 y) {
    // A zero operand short-circuits (the alignment paths would shred precision).
    if (d38_isZero(y)) { return x; }
    if (d38_isZero(x)) { return y; }
    if (x.qExpAndSignBit == y.qExpAndSignBit) {
        return addAlignedLikeSign(x, y);
    }
    if (d38_qExp(x) == d38_qExp(y)) {
        return addAlignedUnlikeSign(x, y);
    }
    if (d38_signFlag(x) == d38_signFlag(y)) {
        return addUnalignedLikeSign(x, y);
    }
    return addUnalignedUnlikeSign(x, y);
}

D38 d38_subtract(D38 x, D38 y) {
    return d38_add(x, d38_negated(y));
}

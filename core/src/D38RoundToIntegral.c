// SPDX-License-Identifier: MIT
#include "D38RoundToIntegral.h"

#include "DivPow10.h"  // div_128_pow10_checked_q128res, div_128_pow10_q128res
#include "MulPow10.h"  // mulPow10_128_128
#include "U128Arith.h" // add/isZero/fromLoHi

D38 d38_roundToIntegralTiesToAway(D38 x) {
    int q = d38_qExp(x);
    if (q >= 0) {
        return x; // already integral
    }
    if (d38_isZero(x)) {
        return d38_fromSignQExp_64x64(d38_signFlag(x), 0, 0, 0);
    }
    bool sign = d38_signFlag(x);
    int dropDigits = -q;
    // _checked_ handles dropDigits >= digitLen (e.g. 0.5 -> quot 0 + HALF).
    Quot128Residue qr = div_128_pow10_checked_q128res(d38_u128(x), dropDigits);
    U128 quot = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    if (qr.residue == RESIDUE_HALF || qr.residue == RESIDUE_GT_HALF) {
        quot = add_128_128x128(quot.dw0, quot.dw1, 1, 0); // ties away from zero
    }
    if (isZero_bool_128(quot.dw0, quot.dw1)) {
        return d38_fromSignQExp_64x64(sign, 0, 0, 0);
    }
    return d38_fromSignQExp_64x64(sign, 0, quot.dw0, quot.dw1);
}

D38 d38_roundToIntegralTowardNegative(D38 x) {
    int q = d38_qExp(x);
    if (q >= 0) {
        return x; // already integral
    }
    if (d38_isZero(x)) {
        return d38_fromSignQExp_64x64(d38_signFlag(x), 0, 0, 0);
    }
    bool sign = d38_signFlag(x);
    int dropDigits = -q;
    Quot128Residue qr = div_128_pow10_checked_q128res(d38_u128(x), dropDigits);
    U128 quot = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    // floor: positive truncates toward zero; negative with any remainder steps
    // one more negative (magnitude + 1).
    if (sign && qr.residue != RESIDUE_EXACT) {
        quot = add_128_128x128(quot.dw0, quot.dw1, 1, 0);
    }
    if (isZero_bool_128(quot.dw0, quot.dw1)) {
        return d38_fromSignQExp_64x64(sign, 0, 0, 0);
    }
    return d38_fromSignQExp_64x64(sign, 0, quot.dw0, quot.dw1);
}

int64_t d38_toLongOrMin(D38 x) {
    if (d38_isZero(x)) {
        return 0;
    }
    int q = d38_qExp(x);
    bool sign = d38_signFlag(x);
    int digitLen = d38_digitLen(x);
    U128 u128 = d38_u128(x);

    U128 mag;
    if (q == 0) {
        mag = u128;
    } else if (q > 0) {
        if (q > 18) { return INT64_MIN; }
        mag = mulPow10_128_128(u128.dw0, u128.dw1, q); // <= 19 digits, fits U128
    } else {
        int dropDigits = -q;
        if (dropDigits >= digitLen) { return INT64_MIN; } // |x| < 1
        Quot128Residue qr = div_128_pow10_q128res(u128, dropDigits);
        if (qr.residue != RESIDUE_EXACT) { return INT64_MIN; }
        mag = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    }

    if (mag.dw1 != 0) { return INT64_MIN; } // >= 2^64
    uint64_t m = (uint64_t)mag.dw0;
    if (sign) {
        if (m > (uint64_t)INT64_MAX + 1) { return INT64_MIN; }
        return (int64_t)(~m + 1); // -m
    }
    if (m > (uint64_t)INT64_MAX) { return INT64_MIN; }
    return (int64_t)m;
}

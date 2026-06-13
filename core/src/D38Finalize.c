// SPDX-License-Identifier: MIT
#include "D38Finalize.h"

#include "CalcBitLenDigitLen.h" // digitLen_int_256
#include "DivMagic.h"           // div1e1_q128res_128_magic
#include "DivPow10.h"           // div_256_pow10_q128res
#include "PrimitiveTables.h"    // pow10_128_dw0/Dw1, fromLoHi
#include "Residue.h"            // residueMerge
#include "U128Arith.h"          // add/cmp/isZero
#include "Verify.h"

static D38 scaleDownTailD38(bool sign, int qExp, U128 u128, Residue residue) {
    U128 roundUp = {.dw0 = 0, .dw1 = 0};
    if (residue == RESIDUE_GT_HALF || (residue == RESIDUE_HALF && (u128.dw0 & 1) != 0)) {
        roundUp.dw0 = 1;
    }
    U128 candidate = add_128_128x128(u128.dw0, u128.dw1, roundUp.dw0, roundUp.dw1);
    if (cmp_int_128x128(candidate.dw0, candidate.dw1, pow10_128_dw0(38), pow10_128_dw1(38)) < 0) {
        if (isZero_bool_128(candidate.dw0, candidate.dw1)) {
            return D38_ZERO;
        }
        return d38_fromSignQExp(sign, qExp, candidate);
    }
    // Round pushed us to == 10^38: scale down by 10 (exact).
    verify("", cmp_int_128x128(candidate.dw0, candidate.dw1, pow10_128_dw0(38), pow10_128_dw1(38)) == 0);
    return d38_fromSignQExp(sign, qExp + 1, fromLoHi_128_64x64(pow10_128_dw0(37), pow10_128_dw1(37)));
}

D38 finalize38_128(bool sign, int qExp, U128 u128, Residue residue) {
    if (cmp_int_128x128(u128.dw0, u128.dw1, pow10_128_dw0(38), pow10_128_dw1(38)) < 0) {
        U128 roundUp = {.dw0 = 0, .dw1 = 0};
        if (residue == RESIDUE_GT_HALF || (residue == RESIDUE_HALF && (u128.dw0 & 1) != 0)) {
            roundUp.dw0 = 1;
        }
        U128 rounded = add_128_128x128(u128.dw0, u128.dw1, roundUp.dw0, roundUp.dw1);
        if (isZero_bool_128(rounded.dw0, rounded.dw1)) {
            return D38_ZERO;
        }
        if (cmp_int_128x128(rounded.dw0, rounded.dw1, pow10_128_dw0(38), pow10_128_dw1(38)) < 0) {
            return d38_fromSignQExp(sign, qExp, rounded);
        }
        verify("", cmp_int_128x128(rounded.dw0, rounded.dw1, pow10_128_dw0(38), pow10_128_dw1(38)) == 0);
        return d38_fromSignQExp(sign, qExp + 1, fromLoHi_128_64x64(pow10_128_dw0(37), pow10_128_dw1(37)));
    }
    // u128 >= 10^38: scale down by 10, merging residues.
    Quot128Residue qr = div1e1_q128res_128_magic(u128.dw0, u128.dw1);
    U128 scaled = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue totalResidue = residueMerge(qr.residue, residue);
    return scaleDownTailD38(sign, qExp + 1, scaled, totalResidue);
}

D38 finalize38_256(bool sign, int qExp, U256 u256, Residue residue) {
    if (isZero_bool_128(u256.dw2, u256.dw3)) { // hi == 0
        U128 lo = {.dw0 = u256.dw0, .dw1 = u256.dw1};
        return finalize38_128(sign, qExp, lo, residue);
    }
    int digitLen = digitLen_int_256(u256.dw0, u256.dw1, u256.dw2, u256.dw3);
    int qDelta = digitLen - 38;
    verify("", qDelta > 0);
    Quot128Residue qr = div_256_pow10_q128res(u256, qDelta);
    U128 scaled = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue totalResidue = residueMerge(qr.residue, residue);
    return scaleDownTailD38(sign, qExp + qDelta, scaled, totalResidue);
}

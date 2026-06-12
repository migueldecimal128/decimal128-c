// SPDX-License-Identifier: MIT
#include "DivPow10.h"

#include "CalcBitLenDigitLen.h" // digitLen_int_128
#include "DivBarrett.h"         // div_128_pow10_q128res_barrett
#include "DivDirect.h"          // div_128_pow10_q128res_direct
#include "DivMagic.h"           // div1e1_q128res_128_magic
#include "DivPow10Barrett.h"    // BARRETT_POW10_MAX
#include "DivRangeRecipMulPow10.h" // div_128_pow10_q128res_rrmp10
#include "Residue.h"            // residueFromDecadeWithDigitLen_128
#include "Verify.h"

Quot128Residue div_128_pow10_q128res(U128 x, int pow10) {
    verify("", pow10 >= 1 && pow10 < digitLen_int_128(x.dw0, x.dw1));
    if (pow10 <= 19) {
        if (pow10 <= BARRETT_POW10_MAX) {
            if (pow10 == 1) {
                return div1e1_q128res_128_magic(x.dw0, x.dw1);
            }
            return div_128_pow10_q128res_barrett(x, pow10);
        }
        return div_128_pow10_q128res_direct(x, pow10);
    }
    return div_128_pow10_q128res_rrmp10(x, pow10);
}

Quot128Residue div_128_pow10_checked_q128res(U128 x, int pow10) {
    verify("", pow10 >= 0 && pow10 <= 13000);
    if (pow10 == 0) {
        Quot128Residue r = {.quotDw0 = x.dw0, .quotDw1 = x.dw1, .residue = RESIDUE_EXACT};
        return r;
    }
    int digitLen = digitLen_int_128(x.dw0, x.dw1);
    if (pow10 < digitLen) {
        return div_128_pow10_q128res(x, pow10);
    }
    Residue residue;
    if (pow10 > digitLen) {
        residue = digitLen > 0 ? RESIDUE_LT_HALF : RESIDUE_EXACT;
    } else { // pow10 == digitLen
        residue = residueFromDecadeWithDigitLen_128(x.dw0, x.dw1, digitLen);
    }
    Quot128Residue r = {.quotDw0 = 0, .quotDw1 = 0, .residue = residue};
    return r;
}

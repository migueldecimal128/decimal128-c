// SPDX-License-Identifier: MIT
#include "D38Div.h"

#include "D38Finalize.h" // d38_finalize_256
#include "MulPow10.h"    // mulPow10_256_128
#include "Residue.h"     // residueFromRemainderDivisor_128
#include "U256Div.h"     // u256DivRem128, Quot256Rem128
#include "Verify.h"

// A 38-digit-precision quotient lands in [10^37, 10^39) -- 38 OR 39 digits, so
// it can exceed U128. We take u256DivRem128's full U256 quotient and let
// d38_finalize_256 scale the 39-digit case back down (merging residues).
D38 d38_divide(D38 x, D38 y) {
    verify("", !d38_isZero(y));
    if (d38_isZero(x)) {
        return D38_ZERO;
    }
    bool zSign = d38_signFlag(x) != d38_signFlag(y);
    int digitLenDelta = d38_digitLen(x) - d38_digitLen(y);
    int numeratorScale = 38 - digitLenDelta;
    verify("", numeratorScale > 0);

    U256 scaledNumerator = mulPow10_256_128(x.coeffLo64, x.coeffHi64, numeratorScale);
    U128 yU128 = d38_u128(y);
    Quot256Rem128 qr = u256DivRem128(scaledNumerator, yU128);
    U256 quot = {.dw0 = qr.quotDw0, .dw1 = qr.quotDw1, .dw2 = qr.quotDw2, .dw3 = qr.quotDw3};
    Residue residue = residueFromRemainderDivisor_128(qr.remDw0, qr.remDw1, yU128.dw0, yU128.dw1);

    int qExp = d38_qExp(x) - d38_qExp(y) - numeratorScale;
    return d38_finalize_256(zSign, qExp, quot, residue);
}

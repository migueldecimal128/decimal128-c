// SPDX-License-Identifier: MIT
#include "U256Div.h"

#include "CalcBitLenDigitLen.h" // bitLen_int_256
#include "DivKnuth.h"           // div_256_128/256_q256r*_knuth
#include "Residue.h"            // residueFromRemainderDivisor_128
#include "U128Arith.h"          // cmp_int_128x128, isZero_bool_128, fromLoHi
#include "U128DivRem.h"         // divRem_q128r128_128x128
#include "U256.h"               // cmp_int_256x256
#include "U256AddSub.h"         // sub_256_256x256
#include "U256DivRem64.h"       // divRem_q256r64_256x64
#include "Verify.h"

Quot256Rem128 u256DivRem128(U256 x, U128 y) {
    if (y.dw1 == 0) { // divisor fits in 64 bits
        Quot256Rem64 qr = divRem_q256r64_256x64(x.dw0, x.dw1, x.dw2, x.dw3, y.dw0);
        Quot256Rem128 r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .quotDw2 = qr.quotDw2,
                           .quotDw3 = qr.quotDw3, .remDw0 = qr.remDw0, .remDw1 = 0};
        return r;
    }
    if (isZero_bool_128(x.dw2, x.dw3)) { // x fits in 128 bits
        if (cmp_int_128x128(x.dw0, x.dw1, y.dw0, y.dw1) < 0) {
            Quot256Rem128 r = {.quotDw0 = 0, .quotDw1 = 0, .quotDw2 = 0, .quotDw3 = 0,
                               .remDw0 = x.dw0, .remDw1 = x.dw1};
            return r;
        }
        Quot128Rem128 qr = divRem_q128r128_128x128(x.dw0, x.dw1, y.dw0, y.dw1);
        Quot256Rem128 r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .quotDw2 = 0,
                           .quotDw3 = 0, .remDw0 = qr.remDw0, .remDw1 = qr.remDw1};
        return r;
    }
    // x > 2^128 and y > 2^64: full Knuth D.
    return div_256_128_q256r128_knuth(x, y);
}

Quot128Rem128 u256DivRem_128(U256 x, U128 y) {
    Quot256Rem128 qr = u256DivRem128(x, y);
    verify("", (qr.quotDw2 | qr.quotDw3) == 0);
    Quot128Rem128 r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1,
                       .remDw0 = qr.remDw0, .remDw1 = qr.remDw1};
    return r;
}

Quot256Rem256 u256DivRem256(U256 x, U256 y) {
    int yBitLen = bitLen_int_256(y.dw0, y.dw1, y.dw2, y.dw3);

    if (yBitLen <= 64) { // divisor fits in 64 bits
        Quot256Rem64 qr = divRem_q256r64_256x64(x.dw0, x.dw1, x.dw2, x.dw3, y.dw0);
        Quot256Rem256 r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .quotDw2 = qr.quotDw2,
                           .quotDw3 = qr.quotDw3, .remDw0 = qr.remDw0, .remDw1 = 0,
                           .remDw2 = 0, .remDw3 = 0};
        return r;
    }

    int xBitLen = bitLen_int_256(x.dw0, x.dw1, x.dw2, x.dw3);
    int bitLenDelta = xBitLen - yBitLen;

    if (bitLenDelta < 0) { // x < y
        Quot256Rem256 r = {.quotDw0 = 0, .quotDw1 = 0, .quotDw2 = 0, .quotDw3 = 0,
                           .remDw0 = x.dw0, .remDw1 = x.dw1, .remDw2 = x.dw2, .remDw3 = x.dw3};
        return r;
    }

    if (bitLenDelta == 0) {
        int c = cmp_int_256x256(x.dw0, x.dw1, x.dw2, x.dw3, y.dw0, y.dw1, y.dw2, y.dw3);
        if (c < 0) {
            Quot256Rem256 r = {.quotDw0 = 0, .quotDw1 = 0, .quotDw2 = 0, .quotDw3 = 0,
                               .remDw0 = x.dw0, .remDw1 = x.dw1, .remDw2 = x.dw2, .remDw3 = x.dw3};
            return r;
        }
        if (c > 0) {
            U256 rr = sub_256_256x256(x.dw0, x.dw1, x.dw2, x.dw3, y.dw0, y.dw1, y.dw2, y.dw3);
            Quot256Rem256 r = {.quotDw0 = 1, .quotDw1 = 0, .quotDw2 = 0, .quotDw3 = 0,
                               .remDw0 = rr.dw0, .remDw1 = rr.dw1, .remDw2 = rr.dw2, .remDw3 = rr.dw3};
            return r;
        }
        Quot256Rem256 r = {.quotDw0 = 1, .quotDw1 = 0, .quotDw2 = 0, .quotDw3 = 0,
                           .remDw0 = 0, .remDw1 = 0, .remDw2 = 0, .remDw3 = 0};
        return r;
    }

    return div_256_256_q256r256_knuth(x, y);
}

Quot128Residue u256DivResidue_128(U256 x, U128 y) {
    Quot128Rem128 qr = u256DivRem_128(x, y);
    U128 quot = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = residueFromRemainderDivisor_128(qr.remDw0, qr.remDw1, y.dw0, y.dw1);
    Quot128Residue r = {.quotDw0 = quot.dw0, .quotDw1 = quot.dw1, .residue = residue};
    return r;
}

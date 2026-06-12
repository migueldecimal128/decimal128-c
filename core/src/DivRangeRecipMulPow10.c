// SPDX-License-Identifier: MIT
#include "DivRangeRecipMulPow10.h"

#include "CalcBitLenDigitLen.h" // digitLen_int_128
#include "Rrmp10Kernel.h"       // rrmp10Lookup128, divPow10_q128res_128_rrmp10
#include "Verify.h"             // demand

// digitLen range / pow10 range constants for the 128-bit RRMP10 lookup
// triangle. Index 0 of the param table is a "no entry" sentinel.
enum {
    RRMP10_Q_MIN_128 = 21,
    RRMP10_Q_MAXX_128 = 39,  // exclusive
    RRMP10_K_MIN = 20,
    RRMP10_K_MAXX_128 = 38   // exclusive
};

Quot128Residue div_128_pow10_q128res_rrmp10(U128 x, int pow10) {
    int digitLen = digitLen_int_128(x.dw0, x.dw1);
    demand("divRrmp10_128: digitLen out of range",
           digitLen >= RRMP10_Q_MIN_128 && digitLen < RRMP10_Q_MAXX_128);
    demand("divRrmp10_128: pow10 out of range",
           pow10 >= RRMP10_K_MIN && pow10 < RRMP10_K_MAXX_128);
    // The lookup triangle only has rows for k < q; a k >= q call is a
    // quotient-zero (or ltHalf) case the caller must catch upstream.
    demand("divRrmp10_128: pow10 must be < digitLen", pow10 < digitLen);

    int row = digitLen - RRMP10_Q_MIN_128;  // 0..17
    int rowStart = row * (row + 1) / 2;
    int pIndex = rrmp10Lookup128(rowStart + (pow10 - RRMP10_K_MIN));

    return divPow10_q128res_128_rrmp10(x.dw0, x.dw1, pIndex, pow10);
}

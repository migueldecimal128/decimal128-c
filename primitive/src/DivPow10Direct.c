// SPDX-License-Identifier: MIT
#include "DivPow10Direct.h"

#include "PrimitiveTables.h" // pow10_128_dw0/Dw1
#include "Residue.h"         // residueFromRemainderPow10_128
#include "U128DivRem.h"      // divRem_q128r128_128x128, Quot128Rem128

Quot128Residue divPow10_q128res_128_direct(int64_t xDw0, int64_t xDw1, int pow10) {
    Quot128Rem128 qr =
        divRem_q128r128_128x128(xDw0, xDw1, pow10_128_dw0(pow10), pow10_128_dw1(pow10));
    Residue residue = residueFromRemainderPow10_128(qr.remDw0, qr.remDw1, pow10);
    Quot128Residue r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .residue = residue};
    return r;
}

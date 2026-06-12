// SPDX-License-Identifier: MIT
#include "DivBarrett.h"

#include "DivPow10Barrett.h" // divPow10_q128r64_128_barrett, BARRETT_POW10_MAX, Quot128Rem64
#include "PrimitiveTables.h" // fromLoHi_128_64x64
#include "Residue.h"         // residueFromRemainderPow10_64
#include "Verify.h"

Quot128Residue div_128_pow10_q128res_barrett(U128 x, int pow10) {
    verify("", (pow10 >= 1) && (pow10 <= BARRETT_POW10_MAX));
    Quot128Rem64 qr = divPow10_q128r64_128_barrett(x.dw0, x.dw1, pow10);
    U128 q = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
    Residue residue = residueFromRemainderPow10_64(qr.remDw0, pow10);
    Quot128Residue r = {.quotDw0 = q.dw0, .quotDw1 = q.dw1, .residue = residue};
    return r;
}

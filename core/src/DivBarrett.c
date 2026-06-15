// SPDX-License-Identifier: MIT
#include "DivBarrett.h"

#include "DivPow10Barrett.h" // divPow10_q128r64_128_barrett, divPow10_q256r64_256_barrett, BARRETT_POW10_MAX
#include "Residue.h"         // residueFromRemainderPow10_64, residueMerge
#include "U128Arith.h"       // fromLoHi_128_64x64, isZero_bool_128
#include "U256.h"
#include "Verify.h"

static int imin(int a, int b) { return a < b ? a : b; }

static bool u256HiZero(U256 x) { return isZero_bool_128(x.dw2, x.dw3); }

// MARK: - 128-bit Barrett (D128-specialized)

Quot128Residue div_128_pow10_q128res_barrett(U128 x, int pow10) {
    verify("", (pow10 >= 1) && (pow10 <= BARRETT_POW10_MAX));
    Quot128Rem64 qr = divPow10_q128r64_128_barrett(x.dw0, x.dw1, pow10);
    Residue residue = residueFromRemainderPow10_64(qr.remDw0, pow10);
    Quot128Residue r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .residue = residue};
    return r;
}

Quot256Residue div_256_pow10_q256res_barrett(U256 x, int pow10) {
    verify("", (pow10 >= 1) && (pow10 <= BARRETT_POW10_MAX));
    Quot256Rem64 qr = divPow10_q256r64_256_barrett(x.dw0, x.dw1, x.dw2, x.dw3, pow10);
    Residue residue = residueFromRemainderPow10_64(qr.remDw0, pow10);
    Quot256Residue r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1,
                        .quotDw2 = qr.quotDw2, .quotDw3 = qr.quotDw3, .residue = residue};
    return r;
}

Quot128Residue div_256_pow10_q128res_barrett(U256 x, int pow10) {
    verify("", pow10 >= 0 && pow10 <= BARRETT_POW10_MAX);
    Quot256Rem64 qr = divPow10_q256r64_256_barrett(x.dw0, x.dw1, x.dw2, x.dw3, pow10);
    if (!isZero_bool_128(qr.quotDw2, qr.quotDw3)) {
        impossible("div_256_pow10_q128res_barrett: quotient overflows U128");
    }
    Residue residue = residueFromRemainderPow10_64(qr.remDw0, pow10);
    Quot128Residue r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .residue = residue};
    return r;
}

// MARK: - Barrett loops (chunked by BARRETT_POW10_MAX)

Quot128Residue div_256_pow10_q128res_barrett_loop(U256 x, int pow10) {
    verify("", pow10 >= 0 && pow10 <= 77);
    int pow10Remaining = pow10;
    Residue residue = RESIDUE_EXACT;
    U256 t256 = x;
    while (!u256HiZero(t256) && pow10Remaining > 0) {
        int pow10Step = imin(pow10Remaining, BARRETT_POW10_MAX);
        Quot256Residue qr = div_256_pow10_q256res_barrett(t256, pow10Step);
        U256 q256 = {.dw0 = qr.quotDw0, .dw1 = qr.quotDw1, .dw2 = qr.quotDw2, .dw3 = qr.quotDw3};
        t256 = q256;
        residue = residueMerge(qr.residue, residue);
        pow10Remaining -= BARRETT_POW10_MAX;
    }
    demand("", u256HiZero(t256));
    U128 t128 = {.dw0 = t256.dw0, .dw1 = t256.dw1};
    while (pow10Remaining > 0) {
        int pow10Step = imin(pow10Remaining, BARRETT_POW10_MAX);
        Quot128Residue qr = div_128_pow10_q128res_barrett(t128, pow10Step);
        t128 = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        residue = residueMerge(qr.residue, residue);
        pow10Remaining -= BARRETT_POW10_MAX;
    }
    Quot128Residue r = {.quotDw0 = t128.dw0, .quotDw1 = t128.dw1, .residue = residue};
    return r;
}

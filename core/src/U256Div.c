// SPDX-License-Identifier: MIT
#include "U256Div.h"

#include "DivKnuth.h"           // div_256_128_q256r128_knuth
#include "Residue.h"            // residueFromRemainderDivisor_128
#include "U128Arith.h"          // cmp_int_128x128, isZero_bool_128
#include "U128DivRem.h"         // divRem_q128r128_128x128
#include "U256.h"               // U256 type
#include "U256DivRem64.h"       // divRem_q256r64_256x64
#include "U256DivMG_PROTO.h"     // PROTO: g_div_use_mg_proto, u256DivRem_128_mg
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
    // PROTO toggle: full-quotient M&G recip divide (serves the wide-quotient sqrt /
    // D38 callers; the ≤128-bit divide path is intercepted earlier in u256DivRem_128).
    if (g_div_use_mg_proto) {
        return u256DivRem_q256r128_recip(x, y);
    }
    return div_256_128_q256r128_knuth(x, y);
}

Quot128Rem128 u256DivRem_128(U256 x, U128 y) {
    // PROTO toggle: the D128 divide path (quotient <= 128 bits by contract) routes
    // through Möller–Granlund reciprocal divides. Only divide-path sub-cases are
    // replaced; sqrt/D38 use u256DivRem128 directly.
    if (g_div_use_mg_proto) {
        // > 64-bit divisor, x > 2^128: Algorithm 5 (DIV3BY2).
        if (!isZero_bool_128(x.dw2, x.dw3) && y.dw1 != 0) {
            return u256DivRem_128_mg(x, y);
        }
        // 33–64-bit divisor: Algorithm 4 (DIV2BY1).
        if (y.dw1 == 0 && ((uint64_t)y.dw0 >> 32) != 0) {
            Quot256Rem64 qr256 = divRem256by64_div2by1(x, (uint64_t)y.dw0);
            verify("", (qr256.quotDw2 | qr256.quotDw3) == 0);
            Quot128Rem128 r = {.quotDw0 = qr256.quotDw0, .quotDw1 = qr256.quotDw1,
                               .remDw0 = qr256.remDw0, .remDw1 = 0};
            return r;
        }
    }
    Quot256Rem128 qr = u256DivRem128(x, y);
    verify("", (qr.quotDw2 | qr.quotDw3) == 0);
    Quot128Rem128 r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1,
                       .remDw0 = qr.remDw0, .remDw1 = qr.remDw1};
    return r;
}

Quot128Residue u256DivResidue_128(U256 x, U128 y) {
    Quot128Rem128 qr = u256DivRem_128(x, y);
    Residue residue = residueFromRemainderDivisor_128(qr.remDw0, qr.remDw1, y.dw0, y.dw1);
    Quot128Residue r = {.quotDw0 = qr.quotDw0, .quotDw1 = qr.quotDw1, .residue = residue};
    return r;
}

// SPDX-License-Identifier: MIT
#include "U256DivMG.h"

#include "ReciprocalDivMG.h"  // vReciprocal_64_128_mg, divRem_q64r128_192x128x64_v_mg
#include "Tier0.h"            // clz_int_64
#include "U128.h"             // u128_pack
#include "Verify.h"

// Transliterated from decimal128-swift Sources/Core/U256DivMG.swift.
// Native unsigned __int128 carries the 128-bit intermediates exactly.

typedef unsigned __int128 u128mg;

// 256/128 → <=128-bit quotient (the D128 divide hot path): x > 2^128, y > 2^64,
// quotient <= 2^128. One reciprocal build + two DIV3BY2 steps.
Quot128Rem128 div_256_128_q128r128_mg(U256 x, U128 y) {
    verify("", y.dw1 != 0);

    int shift = clz_int_64(y.dw1);  // 0..63 (y.dw1 != 0)
    u128mg yU = u128_pack(y.dw0, y.dw1);
    u128mg d = (shift == 0) ? yU : (yU << shift);  // normalized, top bit set
    uint64_t d1 = (uint64_t)(d >> 64), d0 = (uint64_t)d;
    int64_t v = vReciprocal_64_128_mg((int64_t)d1, (int64_t)d0);

    uint64_t x0 = (uint64_t)x.dw0, x1 = (uint64_t)x.dw1;
    uint64_t x2 = (uint64_t)x.dw2, x3 = (uint64_t)x.dw3;
    uint64_t u0, u1, u2, u3, u4;
    if (shift == 0) {
        u0 = x0; u1 = x1; u2 = x2; u3 = x3; u4 = 0;
    } else {
        int rs = 64 - shift;
        u0 = x0 << shift;
        u1 = (x1 << shift) | (x0 >> rs);
        u2 = (x2 << shift) | (x1 >> rs);
        u3 = (x3 << shift) | (x2 >> rs);
        u4 = x3 >> rs;
    }
    verify("quotient exceeds 128 bits", u4 == 0);

    u128mg rem = ((u128mg)u3 << 64) | u2;  // top 128 bits of normalized dividend; < d
    verify("quotient exceeds 128 bits (qh)", rem < d);

    Quot64Rem128 s1 = divRem_q64r128_192x128x64_v_mg(
        (int64_t)(uint64_t)(rem >> 64), (int64_t)(uint64_t)rem, (int64_t)u1,
        (int64_t)d1, (int64_t)d0, v);
    uint64_t qHi = (uint64_t)s1.quotDw0;
    rem = ((u128mg)(uint64_t)s1.remDw1 << 64) | (uint64_t)s1.remDw0;

    Quot64Rem128 s2 = divRem_q64r128_192x128x64_v_mg(
        (int64_t)(uint64_t)(rem >> 64), (int64_t)(uint64_t)rem, (int64_t)u0,
        (int64_t)d1, (int64_t)d0, v);
    uint64_t qLo = (uint64_t)s2.quotDw0;
    rem = ((u128mg)(uint64_t)s2.remDw1 << 64) | (uint64_t)s2.remDw0;

    u128mg remainder = (shift == 0) ? rem : (rem >> shift);
    Quot128Rem128 res = {.quotDw0 = (int64_t)qLo,
                         .quotDw1 = (int64_t)qHi,
                         .remDw0 = (int64_t)(uint64_t)remainder,
                         .remDw1 = (int64_t)(uint64_t)(remainder >> 64)};
    return res;
}

// 256/128 → full quotient (sqrt / D38), up to ~192 bits. Schoolbook over the
// 5-limb dividend / 2-limb divisor: the top two limbs give the 2^192 digit
// (qh in {0,1}, normalized-divisor property), then one DIV3BY2 per lower limb.
Quot256Rem128 div_256_128_q256r128_mg(U256 x, U128 y) {
    verify("", y.dw1 != 0);
    int shift = clz_int_64(y.dw1);  // 0..63
    u128mg yU = u128_pack(y.dw0, y.dw1);
    u128mg d = (shift == 0) ? yU : (yU << shift);
    uint64_t d1 = (uint64_t)(d >> 64), d0 = (uint64_t)d;
    int64_t v = vReciprocal_64_128_mg((int64_t)d1, (int64_t)d0);

    uint64_t x0 = (uint64_t)x.dw0, x1 = (uint64_t)x.dw1;
    uint64_t x2 = (uint64_t)x.dw2, x3 = (uint64_t)x.dw3;
    uint64_t u0, u1, u2, u3, u4;
    if (shift == 0) {
        u0 = x0; u1 = x1; u2 = x2; u3 = x3; u4 = 0;
    } else {
        int rs = 64 - shift;
        u0 = x0 << shift;
        u1 = (x1 << shift) | (x0 >> rs);
        u2 = (x2 << shift) | (x1 >> rs);
        u3 = (x3 << shift) | (x2 >> rs);
        u4 = x3 >> rs;
    }

    u128mg rem = ((u128mg)u4 << 64) | u3;
    uint64_t qh = 0;
    if (rem >= d) { rem -= d; qh = 1; }  // 2^192 quotient digit (0 or 1)

    Quot64Rem128 s2 = divRem_q64r128_192x128x64_v_mg(
        (int64_t)(uint64_t)(rem >> 64), (int64_t)(uint64_t)rem, (int64_t)u2,
        (int64_t)d1, (int64_t)d0, v);
    uint64_t q2 = (uint64_t)s2.quotDw0;
    rem = ((u128mg)(uint64_t)s2.remDw1 << 64) | (uint64_t)s2.remDw0;

    Quot64Rem128 s1 = divRem_q64r128_192x128x64_v_mg(
        (int64_t)(uint64_t)(rem >> 64), (int64_t)(uint64_t)rem, (int64_t)u1,
        (int64_t)d1, (int64_t)d0, v);
    uint64_t q1 = (uint64_t)s1.quotDw0;
    rem = ((u128mg)(uint64_t)s1.remDw1 << 64) | (uint64_t)s1.remDw0;

    Quot64Rem128 s0 = divRem_q64r128_192x128x64_v_mg(
        (int64_t)(uint64_t)(rem >> 64), (int64_t)(uint64_t)rem, (int64_t)u0,
        (int64_t)d1, (int64_t)d0, v);
    uint64_t q0 = (uint64_t)s0.quotDw0;
    rem = ((u128mg)(uint64_t)s0.remDw1 << 64) | (uint64_t)s0.remDw0;

    u128mg remainder = (shift == 0) ? rem : (rem >> shift);
    Quot256Rem128 res = {.quotDw0 = (int64_t)q0, .quotDw1 = (int64_t)q1,
                         .quotDw2 = (int64_t)q2, .quotDw3 = (int64_t)qh,
                         .remDw0 = (int64_t)(uint64_t)remainder,
                         .remDw1 = (int64_t)(uint64_t)(remainder >> 64)};
    return res;
}

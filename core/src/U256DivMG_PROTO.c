// SPDX-License-Identifier: MIT
#include "U256DivMG_PROTO.h"

#include "Tier0.h"  // clz_int_64
#include "U128.h"   // u128_pack
#include "Verify.h"

// Transliterated from decimal128-swift Sources/Core/U256DivMG_PROTO.swift.
// Native unsigned __int128 carries the 128-bit intermediates exactly.

int g_div_use_mg_proto = 0;

typedef unsigned __int128 u128;

// Single-word reciprocal of the normalized 2-limb divisor (d1:d0), d1's top bit
// set (GMP invert_pi1): extends the single-word reciprocal of d1 (Möller–Granlund
// Alg. 3) to the two-word divisor. Returns v the Alg. 5 (DIV3BY2) step consumes.
// One 128/64 divide.
static inline uint64_t invertPi1_proto(uint64_t d1, uint64_t d0) {
    uint64_t v = (uint64_t)(((u128)-1) / (u128)d1);  // floor((2^128-1)/d1) - 2^64
    uint64_t p = d1 * v + d0;
    if (p < d0) {
        v -= 1;
        if (p >= d1) { v -= 1; p -= d1; }
        p -= d1;
    }
    u128 t = (u128)d0 * v;
    uint64_t t1 = (uint64_t)(t >> 64), t0 = (uint64_t)t;
    p += t1;
    if (p < t1) {
        v -= 1;
        if ((p >= d1) && ((p > d1) || (t0 >= d0))) { v -= 1; }
    }
    return v;
}

// 3-by-2 word division (Möller–Granlund Alg. 5, GMP udiv_qr_3by2). Divides
// (n2:n1:n0) by normalized d=(d1:d0) via reciprocal dinv; requires (n2:n1) < d.
// Returns the 64-bit quotient; *remOut gets the < d remainder. No hardware divide.
static inline uint64_t div3by2_proto(uint64_t n2, uint64_t n1, uint64_t n0,
                                     u128 d, uint64_t d1, uint64_t d0, uint64_t dinv,
                                     u128 *remOut) {
    (void)d1; (void)d0;
    u128 prod = (u128)n2 * dinv;
    uint64_t pHi = (uint64_t)(prod >> 64), pLo = (uint64_t)prod;
    u128 qfull = (((u128)pHi << 64) | pLo) + (((u128)n2 << 64) | n1);
    uint64_t q = (uint64_t)(qfull >> 64);
    uint64_t q0 = (uint64_t)qfull;

    // rem = (n1:n0) - (q+1)*d  (low 128 bits exact; true rem < d)
    u128 n10 = ((u128)n1 << 64) | n0;
    u128 rem = n10 - ((u128)q * d) - d;
    q += 1;

    if ((uint64_t)(rem >> 64) >= q0) { q -= 1; rem += d; }  // estimate one too large
    if (rem >= d) { q += 1; rem -= d; }                     // still one short (rare)
    *remOut = rem;
    return q;
}

// M&G replacement for the Knuth path: x > 2^128, y > 2^64, quotient <= 2^128.
Quot128Rem128 u256DivRem_128_mg(U256 x, U128 y) {
    verify("", y.dw1 != 0);

    int shift = clz_int_64(y.dw1);  // 0..63 (y.dw1 != 0)
    u128 yU = u128_pack(y.dw0, y.dw1);
    u128 d = (shift == 0) ? yU : (yU << shift);  // normalized, top bit set
    uint64_t d1 = (uint64_t)(d >> 64), d0 = (uint64_t)d;
    uint64_t dinv = invertPi1_proto(d1, d0);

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

    u128 rem = ((u128)u3 << 64) | u2;  // top 128 bits of normalized dividend; < d
    verify("quotient exceeds 128 bits (qh)", rem < d);

    u128 r1;
    uint64_t qHi = div3by2_proto((uint64_t)(rem >> 64), (uint64_t)rem, u1, d, d1, d0, dinv, &r1);
    rem = r1;
    u128 r2;
    uint64_t qLo = div3by2_proto((uint64_t)(rem >> 64), (uint64_t)rem, u0, d, d1, d0, dinv, &r2);
    rem = r2;

    u128 remainder = (shift == 0) ? rem : (rem >> shift);
    Quot128Rem128 res = {.quotDw0 = (int64_t)qLo,
                         .quotDw1 = (int64_t)qHi,
                         .remDw0 = (int64_t)(uint64_t)remainder,
                         .remDw1 = (int64_t)(uint64_t)(remainder >> 64)};
    return res;
}

// Single-word reciprocal (Möller–Granlund Alg. 3, GMP invert_limb): the value
// Alg. 4 (DIV2BY1) consumes. d normalized (top bit set). One 128/64 divide.
static inline uint64_t invertLimb_proto(uint64_t d) {
    return (uint64_t)(((u128)-1) / (u128)d);  // floor((2^128-1)/d) - 2^64
}

// 2-by-1 word division (Möller–Granlund Alg. 4, GMP udiv_qrnnd_preinv). Divides
// (u1:u0) by the normalized 1-word divisor d (top bit set) via reciprocal v;
// requires u1 < d. Returns the quotient; *remOut = remainder (< d). No divide.
static inline uint64_t div2by1_proto(uint64_t u1, uint64_t u0, uint64_t d, uint64_t v,
                                     uint64_t *remOut) {
    u128 prod = (u128)u1 * v;
    uint64_t pHi = (uint64_t)(prod >> 64), pLo = (uint64_t)prod;
    u128 qfull = (((u128)pHi << 64) | pLo) + (((u128)u1 << 64) | u0);
    uint64_t q = (uint64_t)(qfull >> 64);
    uint64_t q0 = (uint64_t)qfull;
    q += 1;
    uint64_t r = u0 - q * d;
    if (r > q0) { q -= 1; r += d; }   // estimate one too large
    if (r >= d) { q += 1; r -= d; }   // still one short (rare)
    *remOut = r;
    return q;
}

// M&G Algorithm 4 wrapper for the 33–64-bit-divisor path: U256 / 64-bit d0
// (d0 > 2^32), one reciprocal build + four DIV2BY1 steps, replacing
// divRem256by64's four serial hardware divides.
Quot256Rem64 divRem256by64_div2by1(U256 x, uint64_t d0) {
    verify("", (d0 >> 32) != 0);  // 33–64-bit divisor: shift <= 31, so u4 < d
    int shift = clz_int_64((int64_t)d0);  // 0..31
    uint64_t dn = (shift == 0) ? d0 : (d0 << shift);
    uint64_t v = invertLimb_proto(dn);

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

    uint64_t r = u4, r3, r2, r1, r0;
    uint64_t q3 = div2by1_proto(r, u3, dn, v, &r3); r = r3;
    uint64_t q2 = div2by1_proto(r, u2, dn, v, &r2); r = r2;
    uint64_t q1 = div2by1_proto(r, u1, dn, v, &r1); r = r1;
    uint64_t q0 = div2by1_proto(r, u0, dn, v, &r0); r = r0;

    uint64_t remainder = (shift == 0) ? r : (r >> shift);
    Quot256Rem64 res = {.quotDw0 = (int64_t)q0, .quotDw1 = (int64_t)q1,
                        .quotDw2 = (int64_t)q2, .quotDw3 = (int64_t)q3,
                        .remDw0 = (int64_t)remainder};
    return res;
}

// General full-quotient M&G replacement for div_256_128_q256r128_knuth: x > 2^128,
// y > 2^64, quotient up to ~192 bits (sqrt / D38 consume the full U256 quotient).
// Loops DIV3BY2 (Alg. 5) over the quotient limbs — same kernel, nn-2 steps.
Quot256Rem128 u256DivRem_q256r128_recip(U256 x, U128 y) {
    verify("", y.dw1 != 0);
    int shift = clz_int_64(y.dw1);  // 0..63
    u128 yU = u128_pack(y.dw0, y.dw1);
    u128 d = (shift == 0) ? yU : (yU << shift);
    uint64_t d1 = (uint64_t)(d >> 64), d0 = (uint64_t)d;
    uint64_t dinv = invertPi1_proto(d1, d0);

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

    // Schoolbook over the 5-limb dividend / 2-limb divisor (GMP sbpi1, dn=2).
    u128 rem = ((u128)u4 << 64) | u3;
    uint64_t qh = 0;
    if (rem >= d) { rem -= d; qh = 1; }  // 2^192 quotient digit (0 or 1)
    u128 r2, r1, r0;
    uint64_t q2 = div3by2_proto((uint64_t)(rem >> 64), (uint64_t)rem, u2, d, d1, d0, dinv, &r2); rem = r2;
    uint64_t q1 = div3by2_proto((uint64_t)(rem >> 64), (uint64_t)rem, u1, d, d1, d0, dinv, &r1); rem = r1;
    uint64_t q0 = div3by2_proto((uint64_t)(rem >> 64), (uint64_t)rem, u0, d, d1, d0, dinv, &r0); rem = r0;

    u128 remainder = (shift == 0) ? rem : (rem >> shift);
    Quot256Rem128 res = {.quotDw0 = (int64_t)q0, .quotDw1 = (int64_t)q1,
                         .quotDw2 = (int64_t)q2, .quotDw3 = (int64_t)qh,
                         .remDw0 = (int64_t)(uint64_t)remainder,
                         .remDw1 = (int64_t)(uint64_t)(remainder >> 64)};
    return res;
}

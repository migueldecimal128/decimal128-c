// SPDX-License-Identifier: MIT
#ifndef FIXED_POINT_EXP_LOG_H
#define FIXED_POINT_EXP_LOG_H

// Fixed-point exp and ln, for pow (D128PowFixedPoint.c). Words are least significant
// first. Products keep the high words and drop the rest, so each is low by less than
// one last bit. Copied from decimal128-c-libbid 7180e91 (src/bid_fixed.h and
// src/bid_explog.h); only expFixed differs: it returns the digits, the exponent and
// whether the fraction is above a half, which the caller rounds, instead of a BID value.

#include <stdbool.h>
#include <stdint.h>

#include "Compiler.h"           // PRIM_ALWAYS_INLINE
#include "FinalizeTte.h"        // p10lo, p10hi, pow10_4, bitLen_u64, digitLen_u128
#include "FixedPointTables.h"
#include "Native128.h"          // addCarry64, subBorrow64

typedef unsigned __int128 u128;
typedef struct { uint64_t w[3]; } F3; // 192 fraction bits unless said otherwise

PRIM_ALWAYS_INLINE u128 u128_of(uint64_t hi, uint64_t lo) { return ((u128)hi << 64) | lo; }
// 10^k for k from 0 to 38
PRIM_ALWAYS_INLINE u128 fixed_ten(int k) { return u128_of(p10hi(k), p10lo(k)); }
PRIM_ALWAYS_INLINE u128 ten33(void) { return u128_of(p10hi(33), p10lo(33)); }

PRIM_ALWAYS_INLINE F3 f3_load(const uint64_t *p) { return (F3){{p[0], p[1], p[2]}}; }
PRIM_ALWAYS_INLINE u128 f3_top(const uint64_t *p) { return u128_of(p[2], p[1]); }
PRIM_ALWAYS_INLINE F3 f3_of(u128 a) { return (F3){{0, (uint64_t)a, (uint64_t)(a >> 64)}}; }

PRIM_ALWAYS_INLINE F3 f3_add(F3 a, F3 b, uint64_t *carry) {
    F3 r;
    uint64_t c = addCarry64(0, a.w[0], b.w[0], &r.w[0]);
    c = addCarry64(c, a.w[1], b.w[1], &r.w[1]);
    *carry = addCarry64(c, a.w[2], b.w[2], &r.w[2]);
    return r;
}

PRIM_ALWAYS_INLINE F3 f3_sub(F3 a, F3 b) {
    F3 r;
    uint64_t c = subBorrow64(0, a.w[0], b.w[0], &r.w[0]);
    c = subBorrow64(c, a.w[1], b.w[1], &r.w[1]);
    subBorrow64(c, a.w[2], b.w[2], &r.w[2]);
    return r;
}

// The high 192 bits of a * b.
PRIM_ALWAYS_INLINE F3 f3_mul(F3 a, F3 b) {
    uint64_t c, r1, r2, r3, r4;
    u128 t = (u128)a.w[0] * b.w[0];
    t = (u128)a.w[0] * b.w[1] + (uint64_t)(t >> 64);
    r1 = (uint64_t)t;
    t = (u128)a.w[0] * b.w[2] + (uint64_t)(t >> 64);
    r2 = (uint64_t)t;
    r3 = (uint64_t)(t >> 64);
    t = (u128)a.w[1] * b.w[0] + r1;
    c = (uint64_t)(t >> 64);
    t = (u128)a.w[1] * b.w[1] + r2 + c;
    r2 = (uint64_t)t;
    c = (uint64_t)(t >> 64);
    t = (u128)a.w[1] * b.w[2] + r3 + c;
    r3 = (uint64_t)t;
    r4 = (uint64_t)(t >> 64);
    t = (u128)a.w[2] * b.w[0] + r2;
    c = (uint64_t)(t >> 64);
    t = (u128)a.w[2] * b.w[1] + r3 + c;
    r3 = (uint64_t)t;
    c = (uint64_t)(t >> 64);
    t = (u128)a.w[2] * b.w[2] + r4 + c;
    return (F3){{r3, (uint64_t)t, (uint64_t)(t >> 64)}};
}

// The high 192 bits of a * a.
PRIM_ALWAYS_INLINE F3 f3_sqr(F3 a) {
    // The products of two different words, doubled, and the squares of the words.
    u128 t = (u128)a.w[0] * a.w[1];
    uint64_t c1 = (uint64_t)t;
    t = (u128)a.w[0] * a.w[2] + (uint64_t)(t >> 64);
    uint64_t c2 = (uint64_t)t;
    t = (u128)a.w[1] * a.w[2] + (uint64_t)(t >> 64);
    uint64_t c3 = (uint64_t)t, c4 = (uint64_t)(t >> 64);
    u128 s0 = (u128)a.w[0] * a.w[0], s1 = (u128)a.w[1] * a.w[1], s2 = (u128)a.w[2] * a.w[2];
    uint64_t low;
    F3 r;
    uint64_t c = addCarry64(0, c1 << 1, (uint64_t)(s0 >> 64), &low);
    c = addCarry64(c, (c2 << 1) | (c1 >> 63), (uint64_t)s1, &low);
    c = addCarry64(c, (c3 << 1) | (c2 >> 63), (uint64_t)(s1 >> 64), &r.w[0]);
    c = addCarry64(c, (c4 << 1) | (c3 >> 63), (uint64_t)s2, &r.w[1]);
    r.w[2] = (uint64_t)(s2 >> 64) + (c4 >> 63) + c;
    return r;
}

// The high 128 bits of a * b.
PRIM_ALWAYS_INLINE u128 mulhi128(u128 a, u128 b) {
    uint64_t a0 = (uint64_t)a, a1 = (uint64_t)(a >> 64), b0 = (uint64_t)b, b1 = (uint64_t)(b >> 64);
    u128 x = (u128)a0 * b1, y = (u128)a1 * b0;
    u128 m = (((u128)a0 * b0) >> 64) + (uint64_t)x + (uint64_t)y;
    return (u128)a1 * b1 + (x >> 64) + (y >> 64) + (m >> 64);
}

// r[0 .. na+nb) = a * b
PRIM_ALWAYS_INLINE void words_mul(uint64_t *r, const uint64_t *a, int na, const uint64_t *b, int nb) {
    for (int i = 0; i < na + nb; i++) r[i] = 0;
    for (int i = 0; i < na; i++) {
        uint64_t c = 0;
        for (int j = 0; j < nb; j++) {
            u128 t = (u128)a[i] * b[j] + r[i + j] + c;
            r[i + j] = (uint64_t)t;
            c = (uint64_t)(t >> 64);
        }
        r[i + nb] = c;
    }
}

// r[0 .. n) = a[0 .. na) >> s
PRIM_ALWAYS_INLINE void words_shr(uint64_t *r, int n, const uint64_t *a, int na, int s) {
    int ws = s >> 6, bs = s & 63;
    for (int i = 0; i < n; i++) {
        uint64_t lo = (i + ws < na) ? a[i + ws] : 0, hi = (i + ws + 1 < na) ? a[i + ws + 1] : 0;
        r[i] = (bs == 0) ? lo : ((lo >> bs) | (hi << (64 - bs)));
    }
}

PRIM_ALWAYS_INLINE void words_negate(uint64_t *a, int n) {
    uint64_t b = 0;
    for (int i = 0; i < n; i++) {
        uint64_t v;
        b = subBorrow64(b, 0, a[i], &v);
        a[i] = v;
    }
}

// c * 10^q for c < 10^34 and -80 <= q < 0, as p / 2^(the return value).
PRIM_ALWAYS_INLINE int words_decimal(uint64_t p[7], u128 c, int q) {
    int j = (15 - q) >> 4;
    uint64_t m = p10lo(16 * j + q), cw[3];
    u128 t = (u128)(uint64_t)c * m;
    cw[0] = (uint64_t)t;
    t = (u128)(uint64_t)(c >> 64) * m + (uint64_t)(t >> 64);
    cw[1] = (uint64_t)t;
    cw[2] = (uint64_t)(t >> 64);
    words_mul(p, cw, 3, FIXED_P10[j], 4);
    return FIXED_P10_SHIFT[j];
}

// |c * 10^q|, below 10^18 and at least 10^-35, as 256 fraction bits and an integer word
PRIM_ALWAYS_INLINE void toFixed(uint64_t o[5], u128 c, int q) {
    if (q >= 0) {
        o[0] = o[1] = o[2] = o[3] = 0;
        o[4] = (uint64_t)c * p10lo(q);
    } else {
        uint64_t p[7];
        int sh = words_decimal(p, c, q);
        words_shr(o, 5, p, 7, sh - 256);
    }
}

// e^x for |x| = o, at most 14200, as y 10^k: y has 188 fraction bits, its error is below 6
// of the last, and it is 1 or a last bit less, to 10. False, never in practice, when r is
// not below ln 10 as computed.
PRIM_ALWAYS_INLINE bool expCore(uint64_t o[5], bool neg, F3 *yOut, int *kOut) {
    uint64_t *f = o;
    int64_t whole = (int64_t)o[4];
    if (neg) { // x, rounded down
        whole = -whole - ((f[0] | f[1] | f[2] | f[3]) != 0);
        words_negate(f, 4);
    }
    // k, then r in [0, ln 10). The estimate of k is off by at most 1.
    double t = ((double)whole + (double)f[3] * 0x1p-64) * 0.43429448190325182765;
    int64_t k = (int64_t)t;
    k -= ((double)k > t);
    uint64_t ak = (uint64_t)((k < 0) ? -k : k), kl[5], r[4], b = 0;
    words_mul(kl, &ak, 1, FIXED_LN10, 4);
    int64_t ki = (int64_t)(2 * ak + kl[4]);
    if (k >= 0) {
        for (int i = 0; i < 4; i++) b = subBorrow64(b, f[i], kl[i], &r[i]);
        whole -= ki + (int64_t)b;
    } else {
        for (int i = 0; i < 4; i++) b = addCarry64(b, f[i], kl[i], &r[i]);
        whole += ki + (int64_t)b;
    }
    if (whole < 0) {
        k--;
        b = 0;
        for (int i = 0; i < 4; i++) b = addCarry64(b, r[i], FIXED_LN10[i], &r[i]);
        whole += 2 + (int64_t)b;
    } else if ((whole > 2) || ((whole == 2) && (r[3] > FIXED_LN10[3]))) {
        k++;
        b = 0;
        for (int i = 0; i < 4; i++) b = subBorrow64(b, r[i], FIXED_LN10[i], &r[i]);
        whole -= 2 + (int64_t)b;
    }
    // r = i1/4 + i2/32 + i3/256 + s, the s < 2^-8 being low by at most 1.1 last bits
    unsigned i1 = ((unsigned)whole << 2) | (unsigned)(r[3] >> 62);
    unsigned i2 = (unsigned)(r[3] >> 59) & 7, i3 = (unsigned)(r[3] >> 56) & 7;
    if (i1 > 9) return false;
    F3 s = {{r[1], r[2], r[3] & ((UINT64_C(1) << 56) - 1)}};
    // e = e^s - 1 = s + s^2 (1/2! + s/3! + ... + s^18/20!). The high terms need 128 bits.
    u128 s2 = u128_of(s.w[2], s.w[1]), h = f3_top(FIXED_FACT[20]);
    for (int n = 19; n >= 9; n--) h = f3_top(FIXED_FACT[n]) + mulhi128(h, s2);
    F3 p = f3_of(h);
    uint64_t none;
    for (int n = 8; n >= 2; n--) p = f3_add(f3_load(FIXED_FACT[n]), f3_mul(p, s), &none);
    F3 e = f3_add(s, f3_mul(f3_mul(s, s), p), &none);
    // Last bits of error, all told: e below 2.7, m below 4.5 (2^-192); a below 1.9, and y
    // below 6 (2^-188). Times 10^33, that is below 2^-75 of a unit in the last place.
    F3 m = f3_load(EXP_T3[i3]);
    m = f3_add(f3_add(m, e, &none), f3_mul(m, e), &none);
    F3 a = f3_load(EXP_T1[i1]);
    a = f3_add(a, f3_mul(a, f3_load(EXP_T2[i2])), &none);
    *yOut = f3_add(a, f3_mul(a, m), &none);
    *kOut = (int)k;
    return true;
}

// The same times 10^n or, when less1, minus 1, as its 34 digits z * 10^e10 and whether the fraction
// after z is above a half; the error is below 2^-window of a unit, and with less1 the result is
// above 10^33. False when that does not decide the rounding, or near the ends of the range.
PRIM_ALWAYS_INLINE bool expFixed(uint64_t o[5], bool neg, int n, bool less1, int window, u128 *zOut, bool *aboveHalf,
                                 int *e10Out) {
    F3 y;
    int k;
    if (!expCore(o, neg, &y, &k)) return false;
    uint64_t ten[2] = {p10lo(33), p10hi(33)}, w[5];
    words_mul(w, y.w, 3, ten, 2);
    u128 z = u128_of((w[3] >> 60) | (w[4] << 4), (w[2] >> 60) | (w[3] << 4));
    u128 fr = u128_of((w[2] << 4) | (w[1] >> 60), (w[1] << 4) | (w[0] >> 60));
    if (less1) {
        u128 one = 0; // in the last of 128 fraction bits
        if (k == 33) {
            z--;
        } else if (k - 33 <= 38) {
            one = ~(u128)0 / fixed_ten(k - 33);
        }
        z -= fr < one;
        fr -= one;
    }
    u128 gap = (u128)1 << (128 - window), half = (u128)1 << 127;
    if ((fr + gap < 2 * gap) || (fr - half + gap < 2 * gap)) return false;
    // The last exponent in range is left out, for rounding up to the next.
    int e10 = k + n - 33;
    if ((z < ten33()) || (z >= 10 * ten33()) || (e10 < -6176) || (e10 > 6110)) return false;
    *zOut = z;
    *aboveHalf = fr >= half;
    *e10Out = e10;
    return true;
}

// s += f
PRIM_ALWAYS_INLINE void addFraction(uint64_t s[4], const uint64_t f[3]) {
    uint64_t b = 0;
    for (int i = 0; i < 3; i++) b = addCarry64(b, s[i], f[i], &s[i]);
    s[3] += b;
}

// s += k (whole + f / 2^256), to within a last bit
PRIM_ALWAYS_INLINE void addMultiple(uint64_t s[4], const uint64_t f[4], uint64_t whole, int k) {
    uint64_t a = (uint64_t)((k < 0) ? -k : k), p[5], b = 0;
    words_mul(p, &a, 1, f, 4);
    p[4] += whole * a;
    if (k >= 0) {
        for (int i = 0; i < 4; i++) b = addCarry64(b, s[i], p[i + 1], &s[i]);
    } else {
        for (int i = 0; i < 4; i++) b = subBorrow64(b, s[i], p[i + 1], &s[i]);
    }
}

// v = (1 + v) a / 2^bits - 1, exactly, with a / 2^bits just above 1 / (1 + v)
PRIM_ALWAYS_INLINE void shrink(uint64_t v[3], uint64_t a, int bits) {
    uint64_t w[4];
    words_mul(w, &a, 1, v, 3);
    w[3] += a;
    for (int i = 0; i < 3; i++) v[i] = (w[i] >> bits) | (w[i + 1] << (64 - bits));
}

// s += ln(1 + v), to within 3 last bits. It overwrites v.
PRIM_ALWAYS_INLINE void lnCore(uint64_t v[3], uint64_t s[4]) {
    unsigned i = (unsigned)(v[2] >> 61);
    addFraction(s, LOG_T1[i]);
    shrink(v, LOG_A1[i], 6);
    i = (unsigned)(v[2] >> 58);
    addFraction(s, LOG_T2[i]);
    shrink(v, LOG_A2[i], 9);
    i = (unsigned)(v[2] >> 55);
    addFraction(s, LOG_T3[i]);
    shrink(v, LOG_A3[i], 12);
    // ln(1 + z) = z - z^2 (1/2 - z/3 + ... - z^23/25). The high terms need 128 bits.
    F3 z = f3_load(v);
    u128 z2 = u128_of(z.w[2], z.w[1]), h = f3_top(FIXED_INV[25]);
    for (int n = 24; n >= 9; n--) h = f3_top(FIXED_INV[n]) - mulhi128(h, z2);
    F3 p = f3_of(h);
    for (int n = 8; n >= 2; n--) p = f3_sub(f3_load(FIXED_INV[n]), f3_mul(p, z));
    F3 l = f3_sub(z, f3_mul(f3_mul(z, z), p));
    addFraction(s, l.w);
}

// |ln(1 + d * 10^q)| or, when neg, |ln(1 - d * 10^q)|, as m / 2^(the return value), for
// d * 10^q below 2^-16. The error is below 2^-187 of it.
PRIM_ALWAYS_INLINE int lnNear1(u128 d, int q, bool neg, uint64_t m[4]) {
    uint64_t p[7];
    int sh = words_decimal(p, d, q), top = 6;
    while (p[top] == 0) top--;
    int cut = 64 * top + bitLen_u64(p[top]) - 192;
    F3 z, f; // |x - 1| = z / 2^(192 + g), and the same as a fraction
    words_shr(z.w, 3, p, 7, cut);
    int g = sh - cut - 192;
    words_shr(f.w, 3, z.w, 3, g);
    F3 h = f3_load(FIXED_INV[13]);
    uint64_t carry = 0;
    for (int n = 12; n >= 2; n--) {
        F3 t = f3_mul(h, f);
        h = neg ? f3_add(f3_load(FIXED_INV[n]), t, &carry) : f3_sub(f3_load(FIXED_INV[n]), t);
    }
    F3 t = f3_mul(z, f3_mul(f, h));
    carry = 0;
    F3 y = neg ? f3_add(z, t, &carry) : f3_sub(z, t);
    for (int i = 0; i < 3; i++) m[i] = y.w[i];
    m[3] = carry;
    return 192 + g;
}

#endif

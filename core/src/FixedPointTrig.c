// SPDX-License-Identifier: MIT
#include "FixedPointTrig.h"

#include <math.h> // floor, frexp, ldexp, sqrt (the 4-word arithmetic)

#include "CalcBitLenDigitLen.h"   // digitLen_u128
#include "FixedPointElementary.h" // fixedDecimal, roundFixed, fixedNudge
#include "FixedPointExpLog.h"     // F3, f3_*, toFixed, FIXED_FACT
#include "FixedPointTrigTables.h"
#include "WidePrecisionTables.h"  // WIDE_PI

#define BN 4
#include "WidePrecisionArithmeticBody.h"

// v times 10^e10, v at least 10^-42 and below 2^128, rounded, its relative error being below
// 2^-(window + 114) (a 34-digit value is below 2^113 units).
static bool roundValue(wf v, int e10, int window, bool neg, Round rounding, Context *ctxnull, D128 *out) {
    uint64_t m[5] = {0, v.w[0], v.w[1], v.w[2], v.w[3]}; // v = m / 2^(320 - v.e)
    int guess = (int)floor(((double)v.e - 1) * 0.30102999566398120);
    u128 z;
    bool aboveHalf;
    if (!fixedDecimal(m, 5, 320 - v.e, &guess, window, &z, &aboveHalf)) { return false; }
    *out = roundFixed(neg, z, aboveHalf, guess - 33 + e10, rounding, ctxnull);
    return true;
}

// sin t / t = 1 - t^2/3! + t^4/5! - ..., for t below 2^-9.9: ten terms leave out less than 2^-250.
static wf sinOverT(wf t2) {
    wf one = W(of)(1), s = one;
    for (uint64_t n = 10; n >= 1; n--) { s = W(sub)(one, W(divw)(W(mul)(t2, s), (2 * n) * (2 * n + 1))); }
    return s;
}

// cos t = 1 - t^2/2! + t^4/4! - ...
static wf cosSeries(wf t2) {
    wf one = W(of)(1), s = one;
    for (uint64_t n = 10; n >= 1; n--) { s = W(sub)(one, W(divw)(W(mul)(t2, s), (2 * n - 1) * (2 * n))); }
    return s;
}

// The 192-bit fraction a shifted left by 2, its top 2 bits being 0.
static F3 f3_shl2(F3 a) {
    return (F3){{a.w[0] << 2, (a.w[1] << 2) | (a.w[0] >> 62), (a.w[2] << 2) | (a.w[1] >> 62)}};
}

static F3 f3_shl1(F3 a) { return (F3){{a.w[0] << 1, (a.w[1] << 1) | (a.w[0] >> 63), (a.w[2] << 1) | (a.w[1] >> 63)}}; }

// a shifted left by z, 0 <= z < 64, its top z bits being 0.
static F3 f3_shl(F3 a, int z) {
    if (z == 0) { return a; }
    return (F3){{a.w[0] << z, (a.w[1] << z) | (a.w[0] >> (64 - z)), (a.w[2] << z) | (a.w[1] >> (64 - z))}};
}

// 1/(2d) for d in [0.5, 1), in (0.5, 1): two Newton steps from a double, 53 -> 106 -> 212 bits.
// Each step is at most the true value (1/d (1 - (1 - dY)^2)), and the products are low, so Y never
// passes 1. The result is low by below 4 last bits.
static F3 halfReciprocal(F3 d) {
    double y = 0.5 / ((double)d.w[2] * 0x1p-64 + (double)d.w[1] * 0x1p-128);
    F3 r = {{0, 0, (y >= 1) ? UINT64_MAX : (uint64_t)(y * 0x1p64)}}, half = {{0, 0, UINT64_C(1) << 63}};
    uint64_t none;
    for (int i = 0; i < 2; i++) { // r += 2 r (1/2 - d r)
        F3 p = f3_mul(d, r);
        if (p.w[2] >> 63) {
            r = f3_sub(r, f3_shl1(f3_mul(r, f3_sub(p, half))));
        } else {
            r = f3_add(r, f3_shl1(f3_mul(r, f3_sub(half, p))), &none);
        }
    }
    return r;
}

// From s2 = s^2, below 2^-16.7: p = 1/3! - s^2/5! + ... + s^14/17! and q = 1/2! - s^2/4! + ... +
// s^14/16!, so that sin s = s - s s^2 p and vers s = 1 - cos s = s^2 q. They leave out s^19/19! and
// s^18/18!, below 2^-215 and 2^-202, and are low by below 4 last bits.
static void sinVersSeries(F3 s2, F3 *p, F3 *q) {
    *p = f3_load(FIXED_FACT[17]);
    *q = f3_load(FIXED_FACT[16]);
    for (int i = 15; i >= 3; i -= 2) { *p = f3_sub(f3_load(FIXED_FACT[i]), f3_mul(s2, *p)); }
    for (int i = 14; i >= 2; i -= 2) { *q = f3_sub(f3_load(FIXED_FACT[i]), f3_mul(s2, *q)); }
}

// The rotation by an angle A of the table: from sin s and vers s = 1 - cos s to sin(A + s) and
// vers(A + s), with sin A and vers A from the table.
//   sin(A + s) = sin A - sin A vers s + sin s - vers A sin s
//   vers(A + s) = vers A + vers s - vers A vers s + sin A sin s
// Every term is in [0, 1), and the sums are too; F3 arithmetic wraps, so the order is free.
static void rotate(const uint64_t sinA[3], const uint64_t versA[3], F3 *sn, F3 *vs) {
    F3 sa = f3_load(sinA), va = f3_load(versA);
    uint64_t none;
    F3 s = f3_add(f3_sub(sa, f3_mul(sa, *vs)), f3_sub(*sn, f3_mul(va, *sn)), &none);
    F3 v = f3_add(f3_sub(f3_add(va, *vs, &none), f3_mul(va, *vs)), f3_mul(sa, *sn), &none);
    *sn = s;
    *vs = v;
}

// m / 2^sh, m three words, rounded: sh at least 0 is made at least 192 by three words below m.
static bool roundWords(F3 m, int sh, int window, bool neg, Round rounding, Context *ctxnull, D128 *out) {
    if (sh < -192) { return false; } // a tan or cot above 2^192
    uint64_t w[6] = {0, 0, 0, m.w[0], m.w[1], m.w[2]};
    int top = (m.w[2] != 0) ? 128 + bitLen_u64(m.w[2]) : (m.w[1] != 0) ? 64 + bitLen_u64(m.w[1]) : bitLen_u64(m.w[0]);
    int guess = (int)floor((double)(top - sh - 1) * 0.30102999566398120);
    u128 z;
    bool aboveHalf;
    if (!fixedDecimal(w, 6, sh + 192, &guess, window, &z, &aboveHalf)) { return false; }
    *out = roundFixed(neg, z, aboveHalf, guess - 33, rounding, ctxnull);
    return true;
}

static bool trigPiOfWords(WideTrigPi fn, bool neg, const uint64_t *o, int no, int sh, int rel, Round rounding,
                          Context *ctxnull, D128 *out);

bool fixedPointTrigPi(WideTrigPi fn, bool neg, u128 n, int k, int a, Round rounding, Context *ctxnull, D128 *out) {
    int sci = digitLen_u128(u128_lo(n), u128_hi(n)) - k; // g is below 10^sci
    if (sci <= -40) { // the series' second term is below 10^-79 of the first
        if (fn != WIDE_SIN_PI && fn != WIDE_TAN_PI) { return false; } // not taken: see the caller
        // pi n / 2^a / 100, times 10^(2 - k), below 10^33 for fixedDecimal: sin a little below,
        // tan a little above
        wf v = W(divw)(W(scale)(W(mul)(W(load)(WIDE_PI, 2), W(of128)(n)), -a), 100);
        return roundValue(v, 2 - k, 130, neg, rounding, ctxnull, out);
    }
    uint64_t o[7];
    int sh = words_decimal(o, n, -k) + a; // g = o / 2^sh, o at least 2^255
    return trigPiOfWords(fn, neg, o, 7, sh, 250, rounding, ctxnull, out);
}

// fn of pi g, g = o / 2^sh in (0, 1/4], o of no words (at most 10) and at least 2^255, its relative
// error below 2^-rel.
static bool trigPiOfWords(WideTrigPi fn, bool neg, const uint64_t *o, int no, int sh, int rel, Round rounding,
                          Context *ctxnull, D128 *out) {
    // sin pi g = sn / 2^(192 + zs), vers pi g = vs / 2^192
    F3 sn, vs, p, q;
    int zs;
    int top = no - 1;
    while (o[top] == 0) { top--; }
    int bits = 64 * top + bitLen_u64(o[top]); // g in [2^(bits - 1 - sh), 2^(bits - sh))
    int zg = sh - bits; // g = G 2^-zg, G in [1/2, 1)
    if ((fn == WIDE_COS_PI) && (zg >= 61)) { // 1 - (pi g)^2/2, below a tenth of a unit from 1
        *out = fixedNudge(neg, u128_of(0, 1), 0, false, rounding, ctxnull);
        return true;
    }
    if (zg >= 13) { // g below 2^-12: t = pi g = T 2^(2 - zg), T = (pi/4) G in [0.39, 0.79)
        F3 gw;
        words_shr(gw.w, 3, o, no, bits - 192); // G's 192 bits, low by below 1
        F3 t = f3_mul(f3_load(TRIG_PI_OVER_4), gw), t2;
        F3 tt = f3_sqr(t); // t^2 = tt 2^(4 - 2 zg), 2 zg - 4 at least 22
        words_shr(t2.w, 3, tt.w, 3, 2 * zg - 4);
        sinVersSeries(t2, &p, &q);
        sn = f3_sub(t, f3_mul(t, f3_mul(t2, p)));
        vs = f3_mul(t2, q);
        zs = zg - 2;
    } else {
        // g = j/1024 + h, h below 2^-10, and s = pi h below 2^-8.3
        uint64_t f[4];
        words_shr(f, 4, o, no, sh - 256); // g's 256 fraction bits
        unsigned j = (unsigned)(f[3] >> 54);
        F3 h = {{f[1], f[2], f[3] & ((UINT64_C(1) << 54) - 1)}};
        F3 s = f3_mul(f3_load(TRIG_PI_OVER_4), f3_shl2(h)), s2 = f3_sqr(s);
        sinVersSeries(s2, &p, &q);
        sn = f3_sub(s, f3_mul(s, f3_mul(s2, p)));
        vs = f3_mul(s2, q);
        rotate(TRIG_SIN[j], TRIG_VERS[j], &sn, &vs);
        zs = 0;
    }
    // Error. Table: g's 192 bits are low by below 1 last bit (2^-192), so s is by below 1 + pi/4
    // + 1; the series are low by below 4; the rotation adds 0.5 for each table value and below 1
    // for each product: sin and vers are within 16 last bits, 2^-188, and sin is at least
    // sin(pi 2^-12), above 2^-10.4: within 2^-177.6 of it. Series: T is within 3 of its last bits
    // and T at least 0.39, so sin is within 2^-188 of it, vers within 2^-190. cos = 1 - vers is
    // at least cos(pi/4), above 2^-0.6: within 2^-187.4 of it. The reciprocals are low by below 4
    // last bits of 1/2 and the products by 1: tan and cot are within 2^-177.4 of them.
    // Windows: R - 114, R being 177 or 187. An error of g below 2^-rel of it adds below 2^(1 - rel)
    // to each result (sin pi g, cos pi g, tan pi g and cot pi g change by at most 1.6 times as much
    // as g, relatively, for g in (0, 1/4]): the windows are at most rel - 116.
    int cap = rel - 116;
    if (cap < 20) { return false; }
    // 1 - vers; for a g below about 2^-96 vers is 0 in 192 bits, and 1 - 2^-192 stands for 1
    F3 c = ((vs.w[0] | vs.w[1] | vs.w[2]) == 0) ? (F3){{UINT64_MAX, UINT64_MAX, UINT64_MAX}} : f3_sub((F3){{0, 0, 0}}, vs);
    switch (fn) {
    case WIDE_SIN_PI: return roundWords(sn, 192 + zs, (cap < 62) ? cap : 62, neg, rounding, ctxnull, out);
    case WIDE_COS_PI: return roundWords(c, 192, (cap < 72) ? cap : 72, neg, rounding, ctxnull, out);
    case WIDE_TAN_PI: // sin / cos = 2 sin (1/(2 cos))
        return roundWords(f3_mul(sn, halfReciprocal(c)), 191 + zs, (cap < 62) ? cap : 62, neg, rounding, ctxnull, out);
    default: { // cos / sin, sin normalized to [1/2, 1) by z
        int z = 64 - bitLen_u64(sn.w[2]);
        return roundWords(f3_mul(c, halfReciprocal(f3_shl(sn, z))), 191 - z - zs, (cap < 62) ? cap : 62, neg, rounding, ctxnull, out);
    }
    }
}

// c mod 10^k, and whether c / 10^k, rounded down, is odd: k from 1 to 34, c below 10^34.
u128 fixedFractionOfTen(u128 c, int k, bool *odd) {
    uint64_t t = p10lo((k < 19) ? k : 19);
    u128 q = u128_div64(c, t);
    uint64_t r = u128_lo(c) - u128_lo(q) * t; // below t, so its low word is all of it
    if (k <= 19) {
        *odd = (u128_lo(q) & 1) != 0;
        return u128_of(0, r);
    }
    uint64_t u = p10lo(k - 19), q2 = u128_lo(q) / u; // q is below 10^15
    *odd = (q2 & 1) != 0;
    return u128_add64(u128_mul64(u128_lo(q) - q2 * u, t), r);
}

// Ten-word numbers, least significant word first.
static void w10_shl1(uint64_t r[10], const uint64_t a[10]) {
    for (int i = 9; i > 0; i--) { r[i] = (a[i] << 1) | (a[i - 1] >> 63); }
    r[0] = a[0] << 1;
}

static bool w10_less(const uint64_t a[10], const uint64_t b[10]) {
    for (int i = 9; i >= 0; i--) {
        if (a[i] != b[i]) { return a[i] < b[i]; }
    }
    return false;
}

static void w10_sub(uint64_t r[10], const uint64_t a[10], const uint64_t b[10]) {
    uint64_t borrow = 0;
    for (int i = 0; i < 10; i++) { borrow = subBorrow64(borrow, a[i], b[i], &r[i]); }
}

// fn of pi g for g = G / (2^(512 + a) 10^k), G of ten words, whose error is below 2^(128 + a) of
// its last places: G scaled by 10^-k as words_decimal does (FixedPointExpLog.h), its relative
// error then 2^-250 more.
static bool trigPiOfFraction(WideTrigPi fn, bool neg, const uint64_t g[10], int a, int k, Round rounding,
                             Context *ctxnull, D128 *out) {
    int top = 9;
    while ((top >= 0) && (g[top] == 0)) { top--; }
    if (top < 0) { return false; }
    int bits = 64 * top + bitLen_u64(g[top]);
    if (bits < 256) { return false; } // too near a multiple of pi/2 for 192 bits
    int rel = bits - 1 - 128 - a;
    if (rel > 250) { rel = 250; }
    uint64_t a4[4], o[9];
    words_shr(a4, 4, g, 10, bits - 256); // the top 256 bits, low by below 2^-255 of them
    if (k == 0) { return trigPiOfWords(fn, neg, a4, 4, 768 + a - bits, rel, rounding, ctxnull, out); }
    int j = (15 + k) >> 4;
    uint64_t m = p10lo(16 * j - k), t5[5];
    words_mul(t5, a4, 4, &m, 1);
    words_mul(o, t5, 5, FIXED_P10[j], 4);
    return trigPiOfWords(fn, neg, o, 9, FIXED_P10_SHIFT[j] + 768 + a - bits, rel, rounding, ctxnull, out);
}

bool fixedPointTrig(WideTrig fn, bool xneg, u128 c, int q, Round rounding, Context *ctxnull, D128 *out) {
    // |x| / pi = c 10^q / pi = y / (2^512 10^k): y low by below X 2^-512 of a unit, below 2^128 last
    // places.
    u128 x = c;
    for (int i = q; i > 0; i -= 19) {
        uint64_t t = p10lo((i < 19) ? i : 19);
        x = u128_add(u128_mul64(u128_lo(x), t), u128_of(u128_hi(x) * t, 0));
    }
    int k = (q < 0) ? -q : 0;
    uint64_t y[10], xw[2] = {u128_lo(x), u128_hi(x)};
    words_mul(y, TRIG_INV_PI, 8, xw, 2);
    if (k > 34) { // |x| below 1/10: g = |x| / pi
        WideTrigPi kn = (fn == WIDE_SIN) ? WIDE_SIN_PI : (fn == WIDE_COS) ? WIDE_COS_PI : WIDE_TAN_PI;
        return trigPiOfFraction(kn, (fn == WIDE_COS) ? false : xneg, y, 0, k, rounding, ctxnull, out);
    }
    // |x| / pi = m + N / D, D = 10^k 2^512, m odd or even: the integer part of y, below 2^112,
    // split exactly by 10^k
    bool odd;
    u128 yi = u128_of(y[9], y[8]), ri = u128_of(0, 0);
    if (k == 0) {
        odd = (y[8] & 1) != 0;
    } else {
        ri = fixedFractionOfTen(yi, k, &odd);
    }
    u128 ten = fixed_ten(k);
    uint64_t n[10] = {y[0], y[1], y[2], y[3], y[4], y[5], y[6], y[7], u128_lo(ri), u128_hi(ri)};
    uint64_t d[10] = {0, 0, 0, 0, 0, 0, 0, 0, u128_lo(ten), u128_hi(ten)}, n2[10], n4[10], g[10];
    // sin pi (m + f) = (-1)^m sin pi f, cos likewise; tan has the period 1
    bool neg = (fn == WIDE_SIN) ? (xneg != odd) : (fn == WIDE_COS) ? odd : xneg;
    w10_shl1(n2, n);
    if (w10_less(d, n2)) { // f above 1/2: sin pi (1 - f) = sin pi f, cos and tan change sign
        w10_sub(n, d, n);
        w10_shl1(n2, n);
        if (fn != WIDE_SIN) { neg = !neg; }
    }
    w10_shl1(n4, n2);
    bool near = !w10_less(d, n4); // f at most 1/4
    WideTrigPi kn;
    switch (fn) {
    case WIDE_SIN: kn = near ? WIDE_SIN_PI : WIDE_COS_PI; break;
    case WIDE_COS: kn = near ? WIDE_COS_PI : WIDE_SIN_PI; break;
    default: kn = near ? WIDE_TAN_PI : WIDE_COT_PI; break;
    }
    if (near) { return trigPiOfFraction(kn, neg, n, 0, k, rounding, ctxnull, out); }
    w10_sub(g, d, n2); // 1/2 - f, times 2
    return trigPiOfFraction(kn, neg, g, 1, k, rounding, ctxnull, out);
}

bool fixedPointTrigNearZero(WideTrig fn, bool xneg, u128 c, int q, Round rounding, Context *ctxnull, D128 *out) {
    // The series in x itself, each 4-word step within 2^-252 of it: R above 244, so the window
    // can be 130, as for the hyperbolic functions near 0. It must be that wide for a short x,
    // whose first terms can be exact in 34 digits: cos 1E-15 = 1 - 5E-31 + 4.2E-62.
    wf x = W(pow10)(W(of128)(c), q), x2 = W(mul)(x, x), v;
    switch (fn) {
    case WIDE_SIN: v = W(mul)(x, sinOverT(x2)); break;
    case WIDE_COS: v = cosSeries(x2); break;
    default: v = W(div)(W(mul)(x, sinOverT(x2)), cosSeries(x2)); break;
    }
    return roundValue(v, 0, 130, (fn == WIDE_COS) ? false : xneg, rounding, ctxnull, out);
}

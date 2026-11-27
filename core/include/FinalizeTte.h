// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_FINALIZETTE_H
#define DECIMAL128C_CORE_FINALIZETTE_H

// The reciprocals of 10^j, j in [1, 76], for the ties-to-even roundings that divide a
// wide value by a power of ten in one multiply (d128_multiply_tte, d128_add_tte,
// d128_fma_tte; GoUbdKernelGapWorkOrder.md L1, L5, FMA).
//
// The division by d = 10^j (1 <= j <= 76) is by a reciprocal. With l = bitLen(d) - 1,
// s = max(l - 6, 0) and m = floor(2^(128+s) / d), for a dividend p < d * 2^120 and
// a = floor(p / 2^s), the estimate qe = floor(a * m / 2^128) is q = floor(p / d) or
// q - 1:
//   - a < 2^127: for s = l - 6, a < d * 2^(120-s) < 2^(l+1+120-l+6); for s = 0,
//     d <= 100 < 2^7 and a = p < 2^127.
//   - m < 2^125, since m <= 2^(128+s) / 2^l.
//   - qe <= p / d, since a <= p / 2^s and m <= 2^(128+s) / d.
//   - p / d - a * m / 2^128 < (a + m + 1) / 2^128 < 1, so q < qe + 2.
// For j <= 34 the remainder p - qe * d is in [0, 2d), below 2^128 (2 * 10^34 < 2^115),
// so it is exact from the low 128 bits alone, and one comparison with d corrects qe.
// Past j = 34 (divRemPow10_256) the divisor and the remainder take four words; the
// bound on m and the proof are unchanged. The quotients here are below
// 10^34 + 1 < 2^120, inside the bound.
//
// The helpers below are force-inlined: Go writes them into their callers by hand
// (its inliner stops at cost 80); C keeps them shared (WorkOrder section 5).

#include <stdint.h>

#include "Compiler.h"        // PRIM_ALWAYS_INLINE
#include "Native128.h"       // umulFull_64_64x64, addCarry64, subBorrow64
#include "PrimitiveTables.h" // pow10_128_dw0/dw1, pow10_256_dw0..3
#include "Tier0.h"           // clz_int_64

// RECIP10_128_M[(j<<1)+0..1] is m = floor(2^(128+s) / 10^j), lo/hi dwords, for j in
// [1, 76]; RECIP10_128_S[j] is its s. Index 0 and the padding are unused; every index
// is masked, so each read is provably in bounds.
extern const int64_t RECIP10_128_M[256];
extern const uint8_t RECIP10_128_S[128];

// The number of significant bits of w (0 for 0): Go's bits.Len64.
PRIM_ALWAYS_INLINE int bitLen_u64(uint64_t w) {
    return 64 - clz_int_64((int64_t)w);
}

// pow10_4 returns 10^t, t in [0, 77], as four words.
PRIM_ALWAYS_INLINE void pow10_4(int t, uint64_t *w0, uint64_t *w1, uint64_t *w2, uint64_t *w3) {
    if (t <= 38) {
        *w0 = (uint64_t)pow10_128_dw0(t);
        *w1 = (uint64_t)pow10_128_dw1(t);
        *w2 = 0;
        *w3 = 0;
        return;
    }
    *w0 = (uint64_t)pow10_256_dw0(t - 39);
    *w1 = (uint64_t)pow10_256_dw1(t - 39);
    *w2 = (uint64_t)pow10_256_dw2(t - 39);
    *w3 = (uint64_t)pow10_256_dw3(t - 39);
}

// digitLen_u128 is the number of decimal digits of (hi:lo) (0 for 0): the estimate
// from the bit length is the count or one short, and it is short exactly when the
// value less 10^t does not borrow. No data-dependent branch.
PRIM_ALWAYS_INLINE int digitLen_u128(uint64_t lo, uint64_t hi) {
    int n = (hi != 0) ? 64 + bitLen_u64(hi) : bitLen_u64(lo);
    int t = (n * 1233) >> 12;
    uint64_t z;
    uint64_t b = subBorrow64(0, lo, (uint64_t)pow10_128_dw0(t), &z);
    b = subBorrow64(b, hi, (uint64_t)pow10_128_dw1(t), &z);
    return t + 1 - (int)b;
}

// digitLen_u256 is the number of decimal digits of (p3:p2:p1:p0), at most 77 (0 for
// 0): the estimate from the bit length is the count or one short, and it is short
// exactly when the value less 10^t does not borrow. The bit length is taken by
// selects: the values of one band vary in which word is the top one.
PRIM_ALWAYS_INLINE int digitLen_u256(uint64_t p0, uint64_t p1, uint64_t p2, uint64_t p3) {
    int n = bitLen_u64(p0);
    n = (p1 != 0) ? 64 + bitLen_u64(p1) : n;
    n = (p2 != 0) ? 128 + bitLen_u64(p2) : n;
    n = (p3 != 0) ? 192 + bitLen_u64(p3) : n;
    int t = (n * 1233) >> 12;
    uint64_t w0, w1, w2, w3, z;
    pow10_4(t, &w0, &w1, &w2, &w3);
    uint64_t b = subBorrow64(0, p0, w0, &z);
    b = subBorrow64(b, p1, w1, &z);
    b = subBorrow64(b, p2, w2, &z);
    b = subBorrow64(b, p3, w3, &z);
    return t + 1 - (int)b;
}

// divRemPow10_recip128 returns (hi:lo) / 10^j and its remainder, for j in [1, 34]
// and a quotient below 2^120, by the reciprocal above and one correction.
PRIM_ALWAYS_INLINE void divRemPow10_recip128(uint64_t lo, uint64_t hi, int j,
                                             uint64_t *q0o, uint64_t *q1o, uint64_t *r0o, uint64_t *r1o) {
    uint64_t d0 = (uint64_t)pow10_128_dw0(j), d1 = (uint64_t)pow10_128_dw1(j);
    unsigned s = RECIP10_128_S[j & 63];
    unsigned sh = s & 63;
    // Go's shifts by 64 give 0; C's are undefined, so a zero shift keeps the word.
    uint64_t a0 = (lo >> sh) | ((sh != 0) ? hi << (64 - sh) : 0);
    uint64_t a1 = hi >> sh;
    if (s >= 64) {
        a0 = hi >> sh;
        a1 = 0;
    }
    uint64_t m0 = (uint64_t)RECIP10_128_M[(j << 1) & 127];
    uint64_t m1 = (uint64_t)RECIP10_128_M[((j << 1) | 1) & 127];
    uint64_t h00, h01, h10, h11, l01, l10, l11, mid, z;
    umulFull_64_64x64(a0, m0, &h00);
    l01 = umulFull_64_64x64(a0, m1, &h01);
    l10 = umulFull_64_64x64(a1, m0, &h10);
    l11 = umulFull_64_64x64(a1, m1, &h11);
    uint64_t c1 = addCarry64(0, h00, l01, &mid);
    uint64_t c2 = addCarry64(0, mid, l10, &z);
    uint64_t q0, q1;
    c1 = addCarry64(c1, h01, h10, &q0);
    c2 = addCarry64(c2, q0, l11, &q0);
    q1 = h11 + c1 + c2;
    uint64_t rh, rl;
    rl = umulFull_64_64x64(q0, d0, &rh);
    rh += q0 * d1 + q1 * d0;
    uint64_t r0, r1;
    uint64_t c = subBorrow64(0, lo, rl, &r0);
    subBorrow64(c, hi, rh, &r1);
    uint64_t lt = subBorrow64(0, r0, d0, &z);
    lt = subBorrow64(lt, r1, d1, &z);
    uint64_t ge = lt ^ 1; // 1 when the remainder reaches d
    c = addCarry64(0, q0, ge, &q0);
    q1 += c;
    c = subBorrow64(0, r0, d0 & (0 - ge), &r0);
    subBorrow64(c, r1, d1 & (0 - ge), &r1);
    *q0o = q0;
    *q1o = q1;
    *r0o = r0;
    *r1o = r1;
}

// divRemPow10_256 returns (p3:p2:p1:p0) / 10^j and the remainder, for j in [1, 76] and
// a quotient below 2^120: the reciprocal above, with the divisor and the remainder in
// four words, and one correction.
PRIM_ALWAYS_INLINE void divRemPow10_256(uint64_t p0, uint64_t p1, uint64_t p2, uint64_t p3, int j,
                                        uint64_t *q0o, uint64_t *q1o, uint64_t *r0o, uint64_t *r1o,
                                        uint64_t *r2o, uint64_t *r3o) {
    uint64_t d0, d1, d2, d3, z;
    pow10_4(j, &d0, &d1, &d2, &d3);
    // a = p >> s, below 2^127: words w and w + 1 of p shifted by sh (s < 248, so
    // w <= 3; the words past p3 are zero).
    unsigned s = RECIP10_128_S[j & 127];
    unsigned w = s >> 6, sh = s & 63;
    uint64_t u[6] = {p0, p1, p2, p3, 0, 0};
    // Go's shift by 64 gives 0; C's is undefined, so a zero shift keeps the word.
    uint64_t a0 = (u[w] >> sh) | ((sh != 0) ? u[w + 1] << (64 - sh) : 0);
    uint64_t a1 = (u[w + 1] >> sh) | ((sh != 0) ? u[w + 2] << (64 - sh) : 0);
    uint64_t m0 = (uint64_t)RECIP10_128_M[(j << 1) & 255];
    uint64_t m1 = (uint64_t)RECIP10_128_M[((j << 1) | 1) & 255];
    uint64_t h00, h01, h10, h11, mid;
    umulFull_64_64x64(a0, m0, &h00);
    uint64_t l01 = umulFull_64_64x64(a0, m1, &h01);
    uint64_t l10 = umulFull_64_64x64(a1, m0, &h10);
    uint64_t l11 = umulFull_64_64x64(a1, m1, &h11);
    uint64_t c1 = addCarry64(0, h00, l01, &mid);
    uint64_t c2 = addCarry64(0, mid, l10, &z);
    uint64_t q0, q1;
    c1 = addCarry64(c1, h01, h10, &q0);
    c2 = addCarry64(c2, q0, l11, &q0);
    q1 = h11 + c1 + c2;
    // r = p - q * d, modulo 2^256.
    uint64_t t1, g1, g2, e1, e2;
    uint64_t t0 = umulFull_64_64x64(q0, d0, &t1);
    uint64_t f1 = umulFull_64_64x64(q0, d1, &g1);
    uint64_t f2 = umulFull_64_64x64(q0, d2, &g2);
    uint64_t k1 = umulFull_64_64x64(q1, d0, &e1);
    uint64_t k2 = umulFull_64_64x64(q1, d1, &e2);
    uint64_t x1, x2, x3;
    uint64_t c = addCarry64(0, t1, f1, &x1);
    uint64_t c3 = addCarry64(c, g1, f2, &x2);
    x3 = g2 + q0 * d3 + c3;
    c = addCarry64(0, x1, k1, &x1);
    c3 = addCarry64(c, x2, e1, &x2);
    x3 += c3;
    c = addCarry64(0, x2, k2, &x2);
    x3 += e2 + q1 * d2 + c;
    uint64_t r0, r1, r2, r3;
    c = subBorrow64(0, p0, t0, &r0);
    c = subBorrow64(c, p1, x1, &r1);
    c = subBorrow64(c, p2, x2, &r2);
    subBorrow64(c, p3, x3, &r3);
    uint64_t lt = subBorrow64(0, r0, d0, &z);
    lt = subBorrow64(lt, r1, d1, &z);
    lt = subBorrow64(lt, r2, d2, &z);
    lt = subBorrow64(lt, r3, d3, &z);
    uint64_t ge = lt ^ 1; // 1 when the remainder reaches d
    c = addCarry64(0, q0, ge, &q0);
    q1 += c;
    c = subBorrow64(0, r0, d0 & (0 - ge), &r0);
    c = subBorrow64(c, r1, d1 & (0 - ge), &r1);
    c = subBorrow64(c, r2, d2 & (0 - ge), &r2);
    subBorrow64(c, r3, d3 & (0 - ge), &r3);
    *q0o = q0;
    *q1o = q1;
    *r0o = r0;
    *r1o = r1;
    *r2o = r2;
    *r3o = r3;
}

#endif

// SPDX-License-Identifier: MIT
#include "DivKnuth.h"

#include <stdint.h>

#include "CalcBitLenDigitLen.h" // bitLen_int_256
#include "Tier0.h"              // lo32_64, hi32_64, clz_int_64, udiv_64_64x64, ushr_64_64, ucmp_int_64x64
#include "U128Arith.h"          // fromLoHi_128_64x64
#include "Verify.h"

// Knuth scratch layout (32 x int64, all zero-initialized): index 0 sentinel,
// 1..9 UN (normalized dividend + high guard), 10..17 VN (normalized divisor),
// 18..25 Q (quotient). The BCE mask wraps indices modulo 32.
#define KNUTHD_BCE 0x1F
#define KNUTHD_UN 1
#define KNUTHD_VN 10
#define KNUTHD_Q 18
#define LOW32 INT64_C(0xFFFFFFFF)

// Non-trapping left shift matching Swift's `<<` (a 32-bit limb << 32 exceeds
// 2^63; a signed shift would be UB). Values are used by bit pattern.
// Logical left shift for 32-bit-limb assembly: shifting bits past the signed
// range is UB in C (and not covered by -fwrapv), so this stays unsigned. It is
// the C realization of Swift's non-trapping `<<`. Wrapping +/-/* use plain
// signed operators (defined by -fwrapv; see top-level CMakeLists).
static int64_t shl(int64_t v, int n) { return (int64_t)((uint64_t)v << n); }

static void loadDividendIntoScratch(int64_t *s, U256 x) {
    s[KNUTHD_UN & KNUTHD_BCE] = lo32_64(x.dw0);
    s[(KNUTHD_UN + 1) & KNUTHD_BCE] = hi32_64(x.dw0);
    s[(KNUTHD_UN + 2) & KNUTHD_BCE] = lo32_64(x.dw1);
    s[(KNUTHD_UN + 3) & KNUTHD_BCE] = hi32_64(x.dw1);
    s[(KNUTHD_UN + 4) & KNUTHD_BCE] = lo32_64(x.dw2);
    s[(KNUTHD_UN + 5) & KNUTHD_BCE] = hi32_64(x.dw2);
    s[(KNUTHD_UN + 6) & KNUTHD_BCE] = lo32_64(x.dw3);
    s[(KNUTHD_UN + 7) & KNUTHD_BCE] = hi32_64(x.dw3);
    // s[KNUTHD_UN + 8] stays 0 (high guard)
}

static void loadDivisorIntoScratch(int64_t *s, U256 y) {
    s[KNUTHD_VN & KNUTHD_BCE] = lo32_64(y.dw0);
    s[(KNUTHD_VN + 1) & KNUTHD_BCE] = hi32_64(y.dw0);
    s[(KNUTHD_VN + 2) & KNUTHD_BCE] = lo32_64(y.dw1);
    s[(KNUTHD_VN + 3) & KNUTHD_BCE] = hi32_64(y.dw1);
    s[(KNUTHD_VN + 4) & KNUTHD_BCE] = lo32_64(y.dw2);
    s[(KNUTHD_VN + 5) & KNUTHD_BCE] = hi32_64(y.dw2);
    s[(KNUTHD_VN + 6) & KNUTHD_BCE] = lo32_64(y.dw3);
    s[(KNUTHD_VN + 7) & KNUTHD_BCE] = hi32_64(y.dw3);
}

static U256 assembleU256FromScratch(const int64_t *s, int offset) {
    U256 r = {.dw0 = shl(s[(offset + 1) & KNUTHD_BCE], 32) | s[offset & KNUTHD_BCE],
              .dw1 = shl(s[(offset + 3) & KNUTHD_BCE], 32) | s[(offset + 2) & KNUTHD_BCE],
              .dw2 = shl(s[(offset + 5) & KNUTHD_BCE], 32) | s[(offset + 4) & KNUTHD_BCE],
              .dw3 = shl(s[(offset + 7) & KNUTHD_BCE], 32) | s[(offset + 6) & KNUTHD_BCE]};
    return r;
}

// Shift scratch[1..length) left by bitCount (1..31); scratch[0] (sentinel) is
// not shifted.
static void normalizeShiftLeft(int64_t *s, int length, int bitCount) {
    int right = 32 - bitCount;
    int i = length - 1;
    while (i >= 1) {
        s[i & KNUTHD_BCE] = (shl(s[i & KNUTHD_BCE], bitCount) | (s[(i - 1) & KNUTHD_BCE] >> right)) & LOW32;
        i -= 1;
    }
}

// Shift the UN region right by bitCount (0..31); peeks scratch[length] (the
// guaranteed-0 high guard). The limb mask absorbs the bitCount == 0 case.
static void denormalizeRemainderShiftRight(int64_t *s, int length, int bitCount) {
    int left = 32 - bitCount;
    int i = 0;
    while (i < length) {
        int idx = KNUTHD_UN + i;
        s[idx & KNUTHD_BCE] = (shl(s[(idx + 1) & KNUTHD_BCE], left) | (s[idx & KNUTHD_BCE] >> bitCount)) & LOW32;
        i += 1;
    }
}

// Multi-word division (Knuth Algorithm D) in base 2^32. On entry: UN holds the
// normalized dividend (m limbs + high guard), VN the normalized divisor (n
// limbs, vn[n-1] >= 2^31). On exit: UN holds the n-limb remainder, Q the
// quotient (m - n + 1 limbs).
static void knuthCore(int64_t *s, int m, int n) {
    verify("", m >= 3 && m <= 8);
    verify("", n >= 2 && n <= 8);
    verify("", m >= n);

    int64_t vn_1 = s[(KNUTHD_VN + n - 1) & KNUTHD_BCE];
    int64_t vn_2 = s[(KNUTHD_VN + n - 2) & KNUTHD_BCE];

    int j = m - n;
    while (j >= 0) {
        int UN_j_n = (KNUTHD_UN + j + n) & KNUTHD_BCE;

        // Estimate qhat = (un[j+n]*B + un[j+n-1]) / vn[n-1].
        int64_t hi = s[UN_j_n];
        int64_t lo = s[(UN_j_n - 1) & KNUTHD_BCE];
        int64_t num = shl(hi, 32) | lo;
        int64_t qhat = udiv_64_64x64(num, vn_1);
        int64_t rhat = num - qhat * vn_1;

        // Two-digit correction.
        while (1) {
            int64_t lhs = qhat * vn_2;
            int64_t rhs = shl(rhat, 32) | s[(UN_j_n - 2) & KNUTHD_BCE];
            if ((ushr_64_64(qhat, 32) == 0) && (ucmp_int_64x64(lhs, rhs) <= 0)) {
                break;
            }
            qhat -= 1;
            rhat += vn_1;
            if (ushr_64_64(rhat, 32) != 0) {
                break;
            }
        }

        // Multiply and subtract: un[j..j+n] -= qhat * vn[0..n-1]. Carry is
        // signed so the arithmetic right shift propagates sign.
        int64_t carry = 0;
        int i = 0;
        while (i < n) {
            int UN_j_i = (KNUTHD_UN + j + i) & KNUTHD_BCE;
            int64_t prod = qhat * s[(KNUTHD_VN + i) & KNUTHD_BCE];
            int64_t prodHi = ushr_64_64(prod, 32);
            int64_t prodLo = prod & LOW32;
            int64_t t = s[UN_j_i] - prodLo - carry;
            s[UN_j_i] = t & LOW32;
            carry = prodHi - (t >> 32);
            i += 1;
        }
        int64_t tFinal = s[UN_j_n] - carry;
        s[UN_j_n] = tFinal & LOW32;

        // Record the quotient digit; subtract 1 if we went negative (add-back).
        int64_t borrow = (tFinal >> 63) & 1;
        s[(KNUTHD_Q + j) & KNUTHD_BCE] = (qhat - borrow) & LOW32;

        if (tFinal < 0) {
            int64_t c2 = 0;
            i = 0;
            while (i < n) {
                int UN_j_i = (KNUTHD_UN + j + i) & KNUTHD_BCE;
                int64_t sum = s[UN_j_i] + s[(KNUTHD_VN + i) & KNUTHD_BCE] + c2;
                s[UN_j_i] = sum & LOW32;
                c2 = sum >> 32;
                i += 1;
            }
            s[UN_j_n] = (s[UN_j_n] + c2) & LOW32;
        }
        j -= 1;
    }
}

// MARK: - Wrappers

Quot256Rem256 div_256_256_q256r256_knuth(U256 x, U256 y) {
    // Preconditions y > 1, x > y are the caller's (u256DivRem256).
    int64_t s[32] = {0};

    loadDividendIntoScratch(s, x);
    int m = ((bitLen_int_256(x.dw0, x.dw1, x.dw2, x.dw3) - 1) >> 5) + 1;

    loadDivisorIntoScratch(s, y);
    int vnNonZeroIndex = (bitLen_int_256(y.dw0, y.dw1, y.dw2, y.dw3) - 1) >> 5;
    int64_t vnNonZeroVal = s[(KNUTHD_VN + vnNonZeroIndex) & KNUTHD_BCE];
    int n = vnNonZeroIndex + 1;
    int shift = clz_int_64(vnNonZeroVal) - 32;

    if (shift != 0) {
        normalizeShiftLeft(s, KNUTHD_VN + n, shift);
    }

    knuthCore(s, m, n);

    denormalizeRemainderShiftRight(s, n, shift);
    U256 rem = assembleU256FromScratch(s, KNUTHD_UN);
    U256 quot = assembleU256FromScratch(s, KNUTHD_Q);

    Quot256Rem256 r = {.quotDw0 = quot.dw0, .quotDw1 = quot.dw1, .quotDw2 = quot.dw2,
                       .quotDw3 = quot.dw3, .remDw0 = rem.dw0, .remDw1 = rem.dw1,
                       .remDw2 = rem.dw2, .remDw3 = rem.dw3};
    return r;
}

Quot256Rem64 div_256_64_q256r64_knuth(U256 x, int64_t y0) {
    verify("", ushr_64_64(y0, 32) != 0);
    verify("", bitLen_int_256(x.dw0, x.dw1, x.dw2, x.dw3) > 64);

    int64_t s[32] = {0};

    loadDividendIntoScratch(s, x);
    int m = ((bitLen_int_256(x.dw0, x.dw1, x.dw2, x.dw3) - 1) >> 5) + 1;

    int shift = clz_int_64(y0); // y0 top 32 bits nonzero -> shift in 0..31
    s[KNUTHD_VN & KNUTHD_BCE] = lo32_64(y0);
    s[(KNUTHD_VN + 1) & KNUTHD_BCE] = hi32_64(y0);

    if (shift != 0) {
        normalizeShiftLeft(s, KNUTHD_VN + 2, shift);
    }

    knuthCore(s, m, 2);

    int64_t remNormalized = shl(s[(KNUTHD_UN + 1) & KNUTHD_BCE], 32) | s[KNUTHD_UN & KNUTHD_BCE];
    int64_t remainder = ushr_64_64(remNormalized, shift);

    U256 quotient = assembleU256FromScratch(s, KNUTHD_Q);
    Quot256Rem64 r = {.quotDw0 = quotient.dw0, .quotDw1 = quotient.dw1,
                      .quotDw2 = quotient.dw2, .quotDw3 = quotient.dw3, .remDw0 = remainder};
    return r;
}

Quot256Rem128 div_256_128_q256r128_knuth(U256 x, U128 y0) {
    verify("", y0.dw1 != 0); // (y0 >> 64) != 0
    verify("", bitLen_int_256(x.dw0, x.dw1, x.dw2, x.dw3) > 128);

    int64_t s[32] = {0};

    loadDividendIntoScratch(s, x);
    int m = ((bitLen_int_256(x.dw0, x.dw1, x.dw2, x.dw3) - 1) >> 5) + 1;

    s[KNUTHD_VN & KNUTHD_BCE] = lo32_64(y0.dw0);
    s[(KNUTHD_VN + 1) & KNUTHD_BCE] = hi32_64(y0.dw0);
    s[(KNUTHD_VN + 2) & KNUTHD_BCE] = lo32_64(y0.dw1);
    s[(KNUTHD_VN + 3) & KNUTHD_BCE] = hi32_64(y0.dw1);

    // n = 3 if y0 < 2^96, else 4.
    int n = (ushr_64_64(y0.dw1, 32) == 0) ? 3 : 4;
    int shift = clz_int_64(s[(KNUTHD_VN + n - 1) & KNUTHD_BCE]) - 32;

    if (shift != 0) {
        normalizeShiftLeft(s, KNUTHD_VN + n, shift);
    }

    knuthCore(s, m, n);

    denormalizeRemainderShiftRight(s, n, shift);
    int64_t r0 = shl(s[(KNUTHD_UN + 1) & KNUTHD_BCE], 32) | s[KNUTHD_UN & KNUTHD_BCE];
    int64_t r1 = shl(s[(KNUTHD_UN + 3) & KNUTHD_BCE], 32) | s[(KNUTHD_UN + 2) & KNUTHD_BCE];
    U128 remainder = fromLoHi_128_64x64(r0, r1);

    U256 quotient = assembleU256FromScratch(s, KNUTHD_Q);
    Quot256Rem128 r = {.quotDw0 = quotient.dw0, .quotDw1 = quotient.dw1,
                       .quotDw2 = quotient.dw2, .quotDw3 = quotient.dw3,
                       .remDw0 = remainder.dw0, .remDw1 = remainder.dw1};
    return r;
}

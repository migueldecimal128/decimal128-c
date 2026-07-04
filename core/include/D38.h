// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D38_H
#define DECIMAL128C_CORE_D38_H

#include <stdbool.h>
#include <stdint.h>

#include "CalcBitLenDigitLen.h" // digitLen_int_128
#include "U128.h"
#include "U128Arith.h" // isZero_bool_128, fromLoHi_128_64x64

// D38 -- the 38-digit internal extended-precision domain (round-half-even, no
// flags, no rounding modes) used by the exp/ln/log10 Padé kernels. Coefficient
// as dword limbs; qExpAndSignBit packs the signed quantum exponent over the sign bit.
typedef struct {
    int64_t coeffLo64;
    int64_t coeffHi64;
    int32_t qExpAndSignBit;
} D38;

// From an explicit sign, qExp, and the coefficient as raw dword limbs (lo, hi).
// Packs (qExp << 1 | sign) and stores the limbs directly — D38 is built only
// from limbs (no U128-accepting factory).
static inline D38 d38_fromSignQExp_64x64(bool sign, int qExp, int64_t coeffLo64, int64_t coeffHi64) {
    D38 d = {.coeffLo64 = coeffLo64, .coeffHi64 = coeffHi64,
             .qExpAndSignBit = (int32_t)(((uint32_t)qExp << 1) | (uint32_t)((sign) ? 1 : 0))};
    return d;
}

// From a packed qExpAndSignBit field and the coefficient as raw dword limbs (lo, hi)
// on the signed int64 surface. The Swift raw-limb D38 ctor.
static inline D38 d38_fromQExpAndSignBit_64x64(int32_t qExpAndSignBit, int64_t coeffLo64, int64_t coeffHi64) {
    D38 d = {.coeffLo64 = coeffLo64, .coeffHi64 = coeffHi64, .qExpAndSignBit = qExpAndSignBit};
    return d;
}

static inline int d38_qExp(D38 x) { return (int)(x.qExpAndSignBit >> 1); }
static inline int d38_signBit(D38 x) { return (int)(x.qExpAndSignBit & 1); }
static inline bool d38_signFlag(D38 x) { return d38_signBit(x) != 0; }
static inline bool d38_isZero(D38 x) { return isZero_bool_128(x.coeffLo64, x.coeffHi64); }
static inline U128 d38_u128(D38 x) { return fromLoHi_128_64x64(x.coeffLo64, x.coeffHi64); }
static inline int d38_digitLen(D38 x) { return digitLen_int_128(x.coeffLo64, x.coeffHi64); }
static inline D38 d38_negated(D38 x) { return d38_fromQExpAndSignBit_64x64(x.qExpAndSignBit ^ 1, x.coeffLo64, x.coeffHi64); }
static inline int d38_sciExp(D38 x) { return d38_qExp(x) + d38_digitLen(x) - 1; }

extern const D38 D38_ZERO;

D38 d38_multiply(D38 x, D38 y);
D38 d38_square(D38 x);
D38 d38_fromInt32(int64_t n);

// Parse an exact <= 38-digit decimal string into a D38 (traps on malformed or
// inexact input). Defined in D128Parse.c (reuses parseFiniteValueText).
D38 d38_parse(const char *s);

// Pade weight-table builders (counted-loop helpers; no closures).
// out and strings/p must hold `count` entries.
void parseD38Weights(const char *const *strings, int count, D38 *out);
void negateOddIndexed(const D38 *p, int count, D38 *out);

#endif

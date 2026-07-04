// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D128_H
#define DECIMAL128C_CORE_D128_H

// D128 -- the in-memory UBD representation (UBD.md Section 3.2), stored as two
// dword limbs.
//
//   layout:
//     top 14 bits: qExp
//     next 1 bit:  sign
//     next 49 bits: coeff hi
//   (ubdLo64 holds the low 64 coefficient bits.)
//
//   non-finite values are coded in special qExp values:
//     INF:  qExp == -8184
//     QNAN: qExp in -8188..-8185
//     SNAN: qExp in -8192..-8189
//   Non-finite coefficients are forced >= 10^34, so a small fast-path
//   add/sub/mul that overflows 112 bits signals non-finite. Since non-finites
//   all have non-zero coefficients, only zero-cohort members have a zero
//   coefficient: coeff == 0 implies zero.
//
// The field list (names, types, lo-first order per D23/D24) is the uniform
// cross-platform surface. Native 128-bit types never appear here; the
// coefficient is reached through the primitive U128 dword surface (§4.7).

#include <stdbool.h>
#include <stdint.h>

#include "CalcBitLenDigitLen.h"
#include "PrimitiveTables.h"
#include "Tier0.h"
#include "U128.h"
#include "U128Arith.h"
#include "Verify.h"

typedef struct {
    int64_t ubdLo64;
    int64_t ubdHi64;
} D128;

// MARK: - Constructors

// Memberwise (the Swift `init(ubdLo64:ubdHi64:)`).
static inline D128 d128_make(int64_t ubdLo64, int64_t ubdHi64) {
    D128 d = {.ubdLo64 = ubdLo64, .ubdHi64 = ubdHi64};
    return d;
}

// From a packed qExp+sign field (low 15 bits) and a canonical coefficient.
static inline D128 d128_fromPackedQExpCoeff(int64_t qExpAndSignBit, U128 coeff) {
    verify("", ushr_64_64(qExpAndSignBit, 15) == 0);
    verify("", isLt_pow10_34_bool_128(coeff.dw0, coeff.dw1));
    // coeff < 10^34 < 2^113, so coeff.dw1 < 2^49 and the qExp/sign bits land
    // clear of it.
    D128 d;
    d.ubdLo64 = coeff.dw0;
    d.ubdHi64 = (int64_t)((uint64_t)qExpAndSignBit << 49) | coeff.dw1;
    return d;
}

// From an explicit sign, qExp, and canonical coefficient.
static inline D128 d128_fromSignQExpCoeff(bool sign, int32_t qExp, U128 coeff) {
    verify("", qExp >= -6176 && qExp <= 6111);
    verify("", isLt_pow10_34_bool_128(coeff.dw0, coeff.dw1));
    int64_t qExpAndSignBit = (int64_t)((uint64_t)(int64_t)qExp << 50)
                           | (int64_t)((uint64_t)((sign) ? 1 : 0) << 49);
    D128 d;
    d.ubdLo64 = coeff.dw0;
    d.ubdHi64 = qExpAndSignBit | coeff.dw1;
    return d;
}

// From a signed integer value (the branching Swift `init(_ value: Int)`).
static inline D128 d128_fromInt64Value(int64_t value) {
    D128 d;
    if (value >= 0) {
        d.ubdLo64 = value;
        d.ubdHi64 = 0;
    } else {
        d.ubdLo64 = -value;
        d.ubdHi64 = INT64_C(1) << 49;
    }
    return d;
}

// MARK: - Field accessors

static inline int64_t d128_hi49(D128 x) { return x.ubdHi64 & ((INT64_C(1) << 49) - 1); }

static inline int d128_signBit(D128 x) { return (int)(ushr_64_64(x.ubdHi64, 49) & 1); }

static inline bool d128_signFlag(D128 x) { return d128_signBit(x) != 0; }

static inline int d128_signMask(D128 x) {
    return (int)((int64_t)((uint64_t)x.ubdHi64 << 14) >> 63);
}

static inline int32_t d128_qExp(D128 x) { return (int32_t)(x.ubdHi64 >> 50); }

static inline int64_t d128_qExpAndSignBit(D128 x) { return ushr_64_64(x.ubdHi64, 49); }

// The coefficient: ubdLo64 plus the masked coeffHi49 (UBD.md Section 3.5).
static inline U128 d128_u128(D128 x) {
    return fromLoHi_128_64x64(x.ubdLo64, d128_hi49(x));
}

// MARK: - Lengths and scientific exponent

static inline int d128_bitLen(D128 x) { return bitLen_int_128(x.ubdLo64, d128_hi49(x)); }

static inline int d128_digitLen(D128 x) { return digitLen_int_128(x.ubdLo64, d128_hi49(x)); }

// The scientific exponent. The two-arg form mirrors the Swift overload whose
// digitLen parameter is shadowed and recomputed.
int d128_sciExp_withDigitLen(D128 x, int digitLen);
int d128_sciExp(D128 x);

// MARK: - Predicates

static inline bool d128_isNegative(D128 x) { return d128_signFlag(x); }

static inline bool d128_isNonFinite(D128 x) { return ushr_64_64(x.ubdHi64, 60) == 7; }

static inline bool d128_isFinite(D128 x) { return ushr_64_64(x.ubdHi64, 60) != 7; }

static inline bool d128_isFIN(D128 x) { return ushr_64_64(x.ubdHi64, 60) != 7; }

// all non-finite values have a non-zero coefficient, so they are excluded here.
static inline bool d128_isZER(D128 x) {
    return ((int64_t)((uint64_t)x.ubdHi64 << 15) | x.ubdLo64) == 0;
}

static inline bool d128_isNotZER(D128 x) {
    return ((int64_t)((uint64_t)x.ubdHi64 << 15) | x.ubdLo64) != 0;
}

static inline bool d128_isFNZ(D128 x) { return d128_isFinite(x) && !d128_isZER(x); }

static inline bool d128_isINF(D128 x) { return ushr_64_64(x.ubdHi64, 59) == 14; }

static inline bool d128_isNAN(D128 x) { return ushr_64_64(x.ubdHi64, 59) == 15; }

static inline bool d128_isNotNAN(D128 x) { return ushr_64_64(x.ubdHi64, 59) != 15; }

static inline bool d128_isQNAN(D128 x) { return ushr_64_64(x.ubdHi64, 58) == 30; }

static inline bool d128_isSNAN(D128 x) { return ushr_64_64(x.ubdHi64, 58) == 31; }

static inline bool d128_isNotSNAN(D128 x) { return ushr_64_64(x.ubdHi64, 58) != 31; }

bool d128_isSubnormal(D128 x);
bool d128_isNormal(D128 x);
bool d128_isCanonical(D128 x);

static inline bool bothFinite(D128 x, D128 y) { return d128_isFIN(x) && d128_isFIN(y); }

// IEEE 754-2019 Section 5.7.2 class codes (matching Intel bid128_class 0-9).
enum {
    CLASS_SIGNALING_NAN = 0,
    CLASS_QUIET_NAN = 1,
    CLASS_NEGATIVE_INFINITY = 2,
    CLASS_NEGATIVE_NORMAL = 3,
    CLASS_NEGATIVE_SUBNORMAL = 4,
    CLASS_NEGATIVE_ZERO = 5,
    CLASS_POSITIVE_ZERO = 6,
    CLASS_POSITIVE_SUBNORMAL = 7,
    CLASS_POSITIVE_NORMAL = 8,
    CLASS_POSITIVE_INFINITY = 9
};

int d128_ieeeClass(D128 x);

// MARK: - Non-finite factories and constants

D128 d128_infinity(bool sign);
D128 d128_nan_64x64(bool sign, bool signaling, int64_t payloadDw0, int64_t payloadDw1);
U128 d128_nanPayload(D128 x);

static inline D128 d128_quieted(D128 x) {
    verify("", d128_isNAN(x));
    D128 d = {.ubdLo64 = x.ubdLo64, .ubdHi64 = x.ubdHi64 & ~(INT64_C(1) << 58)};
    return d;
}

// The canonical non-finite constants. Defined in D128.c and machine-checked
// against the runtime factories in the tests (the regime forbids assuming a
// hand-written bit pattern, §7).
extern const D128 D128_QNAN0;
extern const D128 D128_SNAN0;
extern const D128 D128_POS_INFINITY;
extern const D128 D128_NEG_INFINITY;

// MARK: - Finite factories

D128 d128_zero(bool sign, int32_t qExp);
D128 decimalFNZ_128(bool sign, int32_t qExp, U128 coeff);
D128 decimalFNZ_64x64(bool sign, int32_t qExp, int64_t dw0, int64_t dw1);

// MARK: - Equality and integer conversions

static inline bool d128_bitwiseEQ(D128 x, D128 y) {
    return (x.ubdLo64 == y.ubdLo64) && (x.ubdHi64 == y.ubdHi64);
}

static inline D128 d128_fromInt64(int64_t n) {
    int64_t mask = n >> 63;
    int64_t absv = (n ^ mask) - mask;
    int64_t signBit = mask & (INT64_C(1) << 49);
    D128 d = {.ubdLo64 = absv, .ubdHi64 = signBit};
    return d;
}

static inline D128 d128_fromUInt64(uint64_t u) {
    D128 d = {.ubdLo64 = (int64_t)u, .ubdHi64 = 0};
    return d;
}

#endif

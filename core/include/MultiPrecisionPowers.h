// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_MULTIPRECISIONPOWERS_H
#define DECIMAL128C_CORE_MULTIPRECISIONPOWERS_H

// A small multiple-precision binary floating-point arithmetic, and the
// correctly rounded evaluation built on it: a port of Go's math/decimal
// (internal/decimal mp.go and the parts of elementary.go the powers use), so
// that pown and compound give Go's results bit for bit.
//
// Every operation takes its precision n, in 64-bit words, and truncates its
// result toward zero to n words. An evaluation computes its value at 3 words,
// takes 37 digits (the format's 34 and 3 more), and redoes it at twice the
// precision if an error of the evaluation could change those digits (Ziv's
// strategy). pown and compound use it. Internal to the core.

#include <stdbool.h>
#include <stdint.h>

// An unsigned 128-bit integer (Go's bid.Uint128).
typedef struct {
    uint64_t lo, hi;
} UnsignedInt128;

// The kinds of an UnpackedDecimal, as Go's bid.Kind.
typedef enum { UNPACKED_FINITE = 0, UNPACKED_INFINITY = 1, UNPACKED_NAN = 2 } UnpackedKind;

// An unpacked decimal (Go's dec): a finite one is (-1)^negative * coefficient *
// 10^exponent.
typedef struct {
    UnpackedKind kind;
    bool negative;
    UnsignedInt128 coefficient;
    int exponent;
} UnpackedDecimal;

// A value to be rounded (Go's result): for a finite one, (-1)^negative *
// (coefficient + f) * 10^exponent, with f zero unless sticky is set, and then
// strictly between 0 and 1.
typedef struct {
    UnpackedDecimal value;
    bool sticky;
} UnroundedResult;

// The most words divideWordStrings takes in its dividend or its divisor.
#define WORD_STRING_MAX_WORDS 24

// divideWordStrings sets quotient to floor(dividend / divisor), where both are
// unsigned integers stored as words, least significant first, and returns
// whether the remainder is nonzero. divisor's top word is not zero, divisorCount
// <= dividendCount <= WORD_STRING_MAX_WORDS, and quotient has room for
// dividendCount - divisorCount + 2 words, the top ones zero.
bool divideWordStrings(uint64_t *quotient, const uint64_t *dividend, int dividendCount,
                       const uint64_t *divisor, int divisorCount);

// pown(x, n) = x^n for decimal128 (Go's pownDec): x is the unpacked operand,
// not a NaN unless n is 0.
UnroundedResult multiPrecisionPown128(UnpackedDecimal x, int64_t n);

// compound(x, n) = (1+x)^n for decimal128 (Go's compoundDec): x is the
// unpacked operand, not a NaN unless n is 0.
UnroundedResult multiPrecisionCompound128(UnpackedDecimal x, int64_t n);

#endif

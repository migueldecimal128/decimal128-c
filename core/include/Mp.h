// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_MP_H
#define DECIMAL128C_CORE_MP_H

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
} MpU128;

// The kinds of a MpResult, as Go's bid.Kind.
typedef enum { MP_FINITE = 0, MP_INF = 1, MP_NAN = 2 } MpKind;

// An unpacked decimal (Go's dec): a finite one is (-1)^neg * c * 10^e.
typedef struct {
    MpKind kind;
    bool neg;
    MpU128 c;
    int e;
} MpDec;

// A value to be rounded (Go's result): for a finite one, (-1)^neg * (c + f) *
// 10^e, with f zero unless sticky is set, and then strictly between 0 and 1.
typedef struct {
    MpDec d;
    bool sticky;
} MpResult;

// pown(x, n) = x^n for decimal128 (Go's pownDec): x is the unpacked operand,
// not a NaN unless n is 0.
MpResult mp_pown128(MpDec x, int64_t n);

// compound(x, n) = (1+x)^n for decimal128 (Go's compoundDec): x is the
// unpacked operand, not a NaN unless n is 0.
MpResult mp_compound128(MpDec x, int64_t n);

#endif

// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_RESIDUE_H
#define DECIMAL128C_PRIMITIVE_RESIDUE_H

#include "verify.h"

// A residue classifies the remainder discarded by a truncating operation,
// relative to half an ulp (D17). Encoding: residue = (round << 1) | sticky.
//
//   RESIDUE_EXACT   (0) - remainder == 0
//   RESIDUE_LT_HALF (1) - 0 < 2*remainder < divisor
//   RESIDUE_HALF    (2) - 2*remainder == divisor
//   RESIDUE_GT_HALF (3) - 2*remainder > divisor
//
// D17: a residue is a plain 2-bit int (no wrapper type). C uses an `enum` for
// the named constants (weakly typed, §6.3) and carries the value as `int`.
typedef int Residue;

enum {
    RESIDUE_EXACT = 0,
    RESIDUE_LT_HALF = 1,
    RESIDUE_HALF = 2,
    RESIDUE_GT_HALF = 3
};

// Residue of a single discarded decimal digit, two bits per digit:
// 0 -> EXACT, 1-4 -> LT_HALF, 5 -> HALF, 6-9 -> GT_HALF.
// Map = 0b 11 11 11 11 10 01 01 01 01 00 (digit 9 .. digit 0) = 0xFF954.
static inline Residue residueFromDecimalDigit(int digit) {
    verify("", digit < 10);
    const int DIGIT_MAP = 0xFF954;
    return (DIGIT_MAP >> (digit << 1)) & 3;
}

#endif

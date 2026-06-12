// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_EXCEPTION754_H
#define DECIMAL128C_CORE_EXCEPTION754_H

#include <stdint.h>

// The five IEEE 754-2019 exceptions that may be signaled by decimal
// floating-point operations.
//
// Each constant's value is a fixed bit position within a Flags word. The
// values are part of the on-the-wire flag encoding (XPlatformCoreArchitecture
// Section 6.4); do not reorder. C carries the value as a plain int (§6.3): the
// enum names it, bit-manipulation runs on the integer value.
typedef int Exception754;

enum {
    EXC754_INVALID_OPERATION = 0,
    EXC754_DIVISION_BY_ZERO = 1,
    EXC754_OVERFLOW = 2,
    EXC754_UNDERFLOW = 3,
    EXC754_INEXACT = 4
};

// The bit mask for this exception within an int64_t flag word.
static inline int64_t exception754_mask(Exception754 exception) {
    return (int64_t)1 << exception;
}

#endif

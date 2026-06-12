// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_FLAGS_H
#define DECIMAL128C_CORE_FLAGS_H

#include <stdbool.h>
#include <stdint.h>

#include "Exception754.h"

// Accumulating set of IEEE 754 exception flags.
//
// In Swift, Flags is a reference type so that multiple Context values derived
// from a common parent share one flag sink. The no-heap C port (§4.7) preserves
// that sharing without a heap: Flags is a plain struct the caller owns
// (typically a single stack slot), and a Context refers to it by pointer (see
// Context.h). Mutations through any Context that points at the same Flags are
// visible through all of them.
//
// Flags performs no synchronization; a Context (and therefore its Flags) is for
// use within a single task.
typedef struct {
    int64_t bits;
} Flags;

// A fresh, empty flag sink.
static inline Flags flags_make(void) {
    Flags f = {0};
    return f;
}

static inline void flags_set(Flags *flags, Exception754 exception) {
    flags->bits |= exception754_mask(exception);
}

static inline void flags_clear(Flags *flags, Exception754 exception) {
    flags->bits &= ~exception754_mask(exception);
}

static inline void flags_clearAll(Flags *flags) {
    flags->bits = 0;
}

static inline bool flags_isSet(const Flags *flags, Exception754 exception) {
    return (flags->bits & exception754_mask(exception)) != 0;
}

// Raw flag word. Provided for fast "any flags set?" checks (flags_raw == 0) and
// for serialization in test harnesses.
static inline int64_t flags_raw(const Flags *flags) {
    return flags->bits;
}

static inline bool flags_eq(const Flags *lhs, const Flags *rhs) {
    return lhs->bits == rhs->bits;
}

// Canonical letter rendering of the signaled exceptions -- the lingua franca of
// all three test suites (fptest, Intel, dectest). Maps each flag to its single
// letter: x = inexact, u = underflow, o = overflow, z = divisionByZero,
// i = invalidOperation, emitted in xuozi order regardless of combination.
//
// Writes the letters plus a terminating NUL into out (which must hold at least
// 6 bytes) and returns the letter count. Swift returns a String; the no-library
// C port writes into a caller buffer (§4.7.2).
int flags_exceptionLetters(const Flags *flags, char *out);

#endif

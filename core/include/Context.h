// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_CONTEXT_H
#define DECIMAL128C_CORE_CONTEXT_H

#include <stdbool.h>

#include "Flags.h"
#include "Round.h"

// Configuration and flag-accumulation context for decimal128 arithmetic. It
// carries a rounding direction and a shared Flags sink that accumulates the
// IEEE 754 exception flags raised by operations performed through it.
//
// No-heap model (§4.7): Swift's Context is a reference type whose builder
// methods return a derived Context sharing the same Flags reference. The C port
// keeps the sharing without a heap -- a Context is a small value passed by
// pointer (the `_ctx` / `_ctxnull` seam convention, §2: a non-NULL Context * is
// `_ctx`; a possibly-NULL one is `_ctxnull`), and the Flags sink is a
// caller-owned struct that the Context refers to by pointer. Deriving a context
// that shares flags just copies the pointer (context_withRounding); deriving one
// with a fresh sink takes caller storage for the new Flags
// (context_withRoundingAndNewFlags).
typedef struct {
    Round round;          // the rounding direction applied to inexact results
    Flags *flags;         // shared, non-owning flag sink; non-NULL for a live Context
} Context;

// Designated constructor: a context over the given rounding direction and the
// caller-owned flag sink.
static inline Context context_make(Round rounding, Flags *flags) {
    Context ctx = {.round = rounding, .flags = flags};
    return ctx;
}

// IEEE 754 default context: tiesToEven over the given (caller-owned) sink.
static inline Context context_ieee754(Flags *flags) {
    return context_make(ROUND_TIES_TO_EVEN, flags);
}

// A derived context with a new rounding direction, sharing this context's flag
// sink (mutations remain visible through both).
static inline Context context_withRounding(const Context *ctx, Round newRounding) {
    return context_make(newRounding, ctx->flags);
}

// A derived context with a new rounding direction and a fresh, empty flag sink
// supplied by the caller (no heap). The caller initializes newSink (e.g. via
// flags_make) and owns its storage.
static inline Context context_withRoundingAndNewFlags(Round newRounding, Flags *newSink) {
    return context_make(newRounding, newSink);
}

// Whether the given exception flag is currently set in this context's sink.
static inline bool context_isSet(const Context *ctx, Exception754 exception) {
    return flags_isSet(ctx->flags, exception);
}

static inline bool context_isOverflow(const Context *ctx) {
    return context_isSet(ctx, EXC754_OVERFLOW);
}

static inline bool context_isUnderflow(const Context *ctx) {
    return context_isSet(ctx, EXC754_UNDERFLOW);
}

// Canonical letter rendering of the signaled exceptions (see Flags). out must
// hold at least 6 bytes; returns the letter count.
static inline int context_exceptionLetters(const Context *ctx, char *out) {
    return flags_exceptionLetters(ctx->flags, out);
}

// Whether this context's rounding direction is towardNegative.
static inline bool isRoundTowardNegative(const Context *ctx) {
    return ctx->round == ROUND_TOWARD_NEGATIVE;
}

// The quiet-path counterpart used where no context is threaded.
static inline bool isRoundTowardNegative_quiet(void) {
    return false;
}

// NOTE (Phase B): the D128-valued signal helpers from Context.swift
// (ctxSignalInexact, ctxSignalDivByZero, ctxSignalInvalidOperation,
// ctxNanOperand1/2, the *_quiet family, ...) are deferred until the D128 type
// lands. They set flags here and return a D128, so they belong with D128.

#endif

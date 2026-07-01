// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_CONTEXT_H
#define DECIMAL128C_CORE_CONTEXT_H

#include <stdbool.h>

#include "D128.h"
#include "Flags.h"
#include "InvalidCause.h"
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

// MARK: - D128-valued signal helpers
//
// These set IEEE 754 flags on a (possibly NULL) context and return the D128
// result the operation should yield. The `_ctxnull` variants accept a NULL
// Context (a quiet signal that raises no flags); the `ctx`-typed variants
// require a live context.

// Set INEXACT and return d.
D128 ctxSignalInexact_ctxnull(Context *ctx, D128 d);

// Set OVERFLOW + INEXACT (resp. UNDERFLOW + INEXACT) and return d.
D128 ctxSignalInexactOverflow_ctxnull(Context *ctx, D128 d);
D128 ctxSignalInexactUnderflow_ctxnull(Context *ctx, D128 d);

// Set DIVISION_BY_ZERO (when ctx is non-NULL) and return the signed infinity.
D128 ctxSignalDivByZero_ctxnull(Context *ctxnull, bool sign);

// Set INVALID_OPERATION (when ctx is non-NULL) and return result.
D128 ctxSignalInvalidOperation_ctxnull(Context *ctxnull, InvalidCause cause, D128 result);

// Quiet an sNaN, set INVALID_OPERATION (when ctx is non-NULL), return the quiet
// NaN; the operand must already be a NaN.
D128 ctxSignalSNanOperandFound_ctxnull(Context *ctxnull, D128 nan);

// Select the propagated NaN from one/two NaN operands, signaling on an sNaN.
D128 ctxNanOperand1_ctxnull(Context *ctxnull, D128 x);
D128 ctxNanOperand2_ctxnull(Context *ctxnull, D128 x, D128 y);

// Convenience: signal INVALID_OPERATION yielding a default quiet NaN.
static inline D128 ctxSignalInvalidOperationQNan(Context *ctxnull, InvalidCause cause) {
    return ctxSignalInvalidOperation_ctxnull(ctxnull, cause, D128_QNAN0);
}

// MARK: - Quiet-path counterparts (no context, no flags)

static inline D128 signalInvalidOperation_quiet(InvalidCause invalidCause) {
    (void)invalidCause;
    return D128_QNAN0;
}

static inline D128 signalInvalidOperationWithNaN_quiet(InvalidCause invalidCause, D128 theNaN) {
    (void)invalidCause;
    return theNaN;
}

static inline D128 signalDivByZero_quiet(bool resultSign) {
    return (resultSign) ? D128_NEG_INFINITY : D128_POS_INFINITY;
}

static inline D128 signalInexactOverflow_quiet(D128 dec) { return dec; }

static inline D128 signalInexactUnderflow_quiet(D128 dec) { return dec; }

static inline void signalInvalidCompare_quiet(void) {}

static inline D128 signalSNanOperandFound_quiet(D128 theNaN) {
    verify("", d128_isNAN(theNaN));
    return d128_quieted(theNaN);
}

#endif

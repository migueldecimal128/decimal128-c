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

// The raised exception flags as the raw `Int` bit word, bit positions per
// `Exception754` (`INVALID_OPERATION=0 … INEXACT=4`). This is the Int-typed
// boundary the wrapper reads to build its public `DecimalFlags` OptionSet
// (CrossPlatformArchitecture.md §6.4); only the low 5 bits are ever set.
static inline int context_exceptionFlagsInt(const Context *ctx) {
    return (int)flags_raw(ctx->flags);
}

// Whether this context's rounding direction is towardNegative.
static inline bool isRoundTowardNegative(const Context *ctx) {
    return ctx->round == ROUND_TOWARD_NEGATIVE;
}

// The context-free counterpart of isRoundTowardNegative, used where no context
// is threaded: always false (the default rounding is ties-to-even).
static inline bool isRoundTowardNegative_quiet(void) {
    return false;
}

// MARK: - D128-valued signal helpers
//
// These set IEEE 754 flags on a (possibly NULL) context and return the D128
// result the operation should yield. The `_ctxnull` variants accept a NULL
// Context (a quiet signal that raises no flags); the `ctx`-typed variants
// require a live context.

// Signals inexact and returns d.
D128 ctxSignalInexact_ctxnull(Context *ctx, D128 d);

// Signals overflow and inexact, and returns d.
D128 ctxSignalInexactOverflow_ctxnull(Context *ctx, D128 d);
D128 ctxSignalInexactUnderflow_ctxnull(Context *ctx, D128 d);

// Signals divisionByZero (when ctxnull is non-nil) and returns the infinity of
// the given sign.
D128 ctxSignalDivByZero_ctxnull(Context *ctxnull, bool sign);

// Signals invalidOperation (when ctxnull is non-nil) and returns result.
D128 ctxSignalInvalidOperation_ctxnull(Context *ctxnull, InvalidCause cause, D128 result);

// Returns nan quieted and signals invalidOperation (when ctxnull is non-nil).
// The operand must be a NaN; callers pass one only when an operand was
// signaling.
D128 ctxSignalSNanOperandFound_ctxnull(Context *ctxnull, D128 nan);

// Propagates a single NaN operand: a quiet NaN unchanged; a signaling NaN
// quieted, with invalidOperation signaled.
D128 ctxNanOperand1_ctxnull(Context *ctxnull, D128 x);
// Selects and propagates the NaN of a two-operand operation: x's, unless only
// y is a NaN or only y is signaling. If either operand is signaling, the
// result is quieted and invalidOperation is signaled.
D128 ctxNanOperand2_ctxnull(Context *ctxnull, D128 x, D128 y);

// MARK: - Quiet-path counterparts (no context, no flags)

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

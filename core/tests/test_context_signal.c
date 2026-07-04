// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"

// Phase B: the D128-valued context signal helpers. Flag side effects on a live
// context, NULL-context tolerance, and NaN-operand propagation/quieting.
static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

static U128 u128(int64_t lo, int64_t hi) {
    U128 v = {.dw0 = lo, .dw1 = hi};
    return v;
}

int main(void) {
    Flags sink = flags_make();
    Context ctx = context_ieee754(&sink);

    D128 seven = d128_fromInt64(7);

    D128 r = ctxSignalInexact_ctxnull(&ctx, seven);
    CHECK(d128_bitwiseEQ(r, seven), "inexact returns value");
    CHECK(context_isSet(&ctx, EXC754_INEXACT), "inexact flag set");

    ctxSignalInexactOverflow_ctxnull(&ctx, seven);
    CHECK(context_isOverflow(&ctx) && context_isSet(&ctx, EXC754_INEXACT), "overflow+inexact");

    flags_clearAll(&sink);
    ctxSignalInexactUnderflow_ctxnull(&ctx, seven);
    CHECK(context_isUnderflow(&ctx) && context_isSet(&ctx, EXC754_INEXACT), "underflow+inexact");

    // Division by zero yields the signed infinity and raises the flag.
    flags_clearAll(&sink);
    D128 posInf = ctxSignalDivByZero_ctxnull(&ctx, false);
    CHECK(d128_bitwiseEQ(posInf, D128_POS_INFINITY), "divByZero +inf");
    CHECK(context_isSet(&ctx, EXC754_DIVISION_BY_ZERO), "divByZero flag");
    D128 negInf = ctxSignalDivByZero_ctxnull(NULL, true); // NULL ctx tolerated, no flags
    CHECK(d128_bitwiseEQ(negInf, D128_NEG_INFINITY), "divByZero -inf via NULL ctx");

    // Invalid operation.
    flags_clearAll(&sink);
    D128 q = ctxSignalInvalidOperationQNan(&ctx, INVALID_CAUSE_PARSE_MALFORMED);
    CHECK(d128_bitwiseEQ(q, D128_QNAN0), "invalidOp default qNaN");
    CHECK(context_isSet(&ctx, EXC754_INVALID_OPERATION), "invalidOp flag");

    // sNaN operand: quieted, flag raised.
    flags_clearAll(&sink);
    D128 quieted = ctxSignalSNanOperandFound_ctxnull(&ctx, D128_SNAN0);
    CHECK(d128_isQNAN(quieted) && !d128_isSNAN(quieted), "sNaN found -> quieted");
    CHECK(context_isSet(&ctx, EXC754_INVALID_OPERATION), "sNaN found flag");

    // NaN-operand-1: qNaN passes through quietly; sNaN signals + quiets.
    flags_clearAll(&sink);
    D128 qn = d128_nan_64x64(false, false, 0x55, 0);
    CHECK(d128_bitwiseEQ(ctxNanOperand1_ctxnull(&ctx, qn), qn), "qNaN operand passes through");
    CHECK(!context_isSet(&ctx, EXC754_INVALID_OPERATION), "qNaN raises no flag");
    D128 sn = d128_nan_64x64(false, true, 0x55, 0);
    D128 sn1 = ctxNanOperand1_ctxnull(&ctx, sn);
    CHECK(d128_isQNAN(sn1), "sNaN operand quieted");
    CHECK(context_isSet(&ctx, EXC754_INVALID_OPERATION), "sNaN operand1 flag");

    // NaN-operand-2 selection: prefers x unless x non-NaN, or y is the sNaN.
    flags_clearAll(&sink);
    D128 finite = d128_fromInt64(3);
    CHECK(d128_isQNAN(ctxNanOperand2_ctxnull(&ctx, qn, finite)), "operand2 picks the NaN (x)");
    CHECK(d128_isQNAN(ctxNanOperand2_ctxnull(&ctx, finite, qn)), "operand2 picks the NaN (y)");
    flags_clearAll(&sink);
    // Two quiet NaNs, no signaling -> no flag.
    ctxNanOperand2_ctxnull(&ctx, qn, d128_nan_64x64(true, false, 1, 0));
    CHECK(!context_isSet(&ctx, EXC754_INVALID_OPERATION), "two qNaNs raise no flag");
    // An sNaN among the operands signals.
    ctxNanOperand2_ctxnull(&ctx, qn, sn);
    CHECK(context_isSet(&ctx, EXC754_INVALID_OPERATION), "sNaN operand2 flag");

    // Quiet-path counterparts never touch flags.
    CHECK(d128_bitwiseEQ(signalDivByZero_quiet(true), D128_NEG_INFINITY), "quiet divByZero");
    CHECK(d128_bitwiseEQ(signalInvalidOperation_quiet(INVALID_CAUSE_OTHER), D128_QNAN0),
          "quiet invalidOp");
    CHECK(d128_isQNAN(signalSNanOperandFound_quiet(D128_SNAN0)), "quiet sNaN -> qNaN");

    if (failures == 0) {
        printf("context_signal: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "context_signal: %d failure(s)\n", failures);
    return 1;
}

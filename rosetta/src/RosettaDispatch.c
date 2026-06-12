// SPDX-License-Identifier: MIT
#include "RosettaDispatch.h"

#include <string.h>

#include "D128.h"
#include "RosettaCanonicalOp.h"
#include "RosettaDialect.h"
#include "Verify.h"

// Decode operand 0 on the live ctx.
static D128 op0(const RosettaCase *tc, Context *ctx) {
    return rd_decodeOperand(tc->operands[0], tc->source, ctx);
}

// Parse a boolean result string ("1" -> true, "0" -> false).
static bool expectBool(const char *s) {
    if (strcmp(s, "1") == 0) { return true; }
    demand("dispatch: non-boolean expected for a predicate arm", strcmp(s, "0") == 0);
    return false;
}

static DispatchResult predicate(bool observed, const char *resultStr) {
    DispatchResult dr;
    dr.supported = true;
    dr.observed = rv_bool(observed);
    dr.expected = rv_bool(expectBool(resultStr));
    return dr;
}

DispatchResult rdisp_run(const RosettaCase *tc, Context *ctx) {
    switch (tc->canonicalOp) {
    // Unary predicates -> Bool (quiet, no ctx). These are the arms Phase B Core
    // already provides; the rest light up as later Core phases land.
    case OP_d128_isFinite:    return predicate(d128_isFinite(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isInf:       return predicate(d128_isINF(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isNaN:       return predicate(d128_isNAN(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isQNaN:      return predicate(d128_isQNAN(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isNormal:    return predicate(d128_isNormal(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isSignaling: return predicate(d128_isSNAN(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isSigned:    return predicate(d128_isNegative(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isSubnormal: return predicate(d128_isSubnormal(op0(tc, ctx)), tc->resultStr);
    case OP_d128_isZero:      return predicate(d128_isZER(op0(tc, ctx)), tc->resultStr);
    default: {
        DispatchResult dr;
        dr.supported = false;
        dr.observed = rv_bool(false);
        dr.expected = rv_bool(false);
        return dr;
    }
    }
}

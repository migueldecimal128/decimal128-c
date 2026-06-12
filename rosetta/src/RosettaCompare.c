// SPDX-License-Identifier: MIT
#include "RosettaCompare.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "Flags.h"
#include "RosettaCanonicalOp.h"
#include "Verify.h"

// dectest ops exercised through the legacy *Quiet* runner check value only,
// never flags. Rosetta matches that for these ops from dectest (the same op
// from Intel IS flag-checked -- the leniency is the dectest quiet path's).
static bool dectestValueOnly(int op) {
    switch (op) {
    case OP_d128_abs:
    case OP_d128_copy:
    case OP_d128_negate:
    case OP_d128_copySign:
    case OP_d128_logB:
    case OP_d128_nextUp:
    case OP_d128_nextDown:
    case OP_d128_stripTrailingZeros:
    case OP_d128_sameQuantum:
    case OP_d128_scaleB:
    case OP_d128_compareTotal:
    case OP_d128_compareTotalMag:
    case OP_d128_apply_ctx:
        return true;
    default:
        return false;
    }
}

// By-kind value comparison with the Intel invalid-sentinel allowance: an
// Int-returning op that signals invalid returns a sentinel, and Intel uses
// Int32.min where this library returns Int64.min -- accept either when invalid.
static bool valueMatches(const ResultValue *observed, const ResultValue *expected, bool invalid) {
    if (invalid && observed->kind == RV_INT && expected->kind == RV_INT) {
        int64_t i32min = (int64_t)INT32_MIN;
        int64_t i64min = INT64_MIN;
        bool oSent = observed->i == i32min || observed->i == i64min;
        bool eSent = expected->i == i32min || expected->i == i64min;
        if (oSent && eSent) { return true; }
    }
    return rv_equalsByKind(observed, expected);
}

static Verdict plain(const RosettaCase *tc, const ResultValue *observed,
                     const ResultValue *expected, const char *observedFlags) {
    bool invalid = strchr(observedFlags, 'i') != NULL;
    bool valueOK = valueMatches(observed, expected, invalid);
    bool checkFlags = !(tc->source == SRC_DECTEST && dectestValueOnly(tc->canonicalOp));
    bool flagsOK = !checkFlags || strcmp(observedFlags, tc->expectedFlags) == 0;

    Verdict v;
    if (valueOK && flagsOK) {
        v.pass = true;
        v.detail[0] = '\0';
        return v;
    }
    v.pass = false;
    char ob[64], ex[64];
    rv_describe(observed, ob, sizeof ob);
    rv_describe(expected, ex, sizeof ex);
    snprintf(v.detail, sizeof v.detail,
             "value obs: %s exp: %s ok=%d\n  flags obs: '%s' exp: '%s' ok=%d checked=%d",
             ob, ex, valueOK, observedFlags, tc->expectedFlags, flagsOK, checkFlags);
    return v;
}

Verdict rcmp_reconcile(const RosettaCase *tc, const ResultValue *observed,
                       const ResultValue *expected, Context *ctx) {
    char observedFlags[8];
    flags_exceptionLetters(ctx->flags, observedFlags);
    switch (tc->source) {
    case SRC_DECTEST:
    case SRC_INTEL:
    case SRC_NATIVE:
        return plain(tc, observed, expected, observedFlags);
    case SRC_FPTEST:
        impossible("compare: fptest trap-unwrap path not yet ported (Phase R0 cont.)");
    }
    impossible("compare: unknown source");
}

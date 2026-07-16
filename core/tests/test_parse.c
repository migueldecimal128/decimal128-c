// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "Context.h"
#include "D128.h"
#include "D128Parse.h"

// d128_parse -- IEEE 754-2019 §5.4.2 convertFromDecimalCharacter, strict form.
//
// The (input -> value/class) coverage -- cohort-preserving finite parses,
// underscore separators, every Infinity/NaN spelling and payload, and the
// syntactic reject set -- now lives as native Rosetta cases in
// resources/rosetta/native/parse.txt, run through both the core (run_native)
// and the public-API (run_native_pub) harness.
//
// What remains here is what the space-delimited native grammar cannot carry as
// a single (op, operand, result) token, plus the two behaviors that are not
// (input -> value) table rows:
//   - the reject cases whose operand IS empty or contains whitespace;
//   - the INVALID_OPERATION flag side-effect on a failing ctx parse;
//   - the never-fails d128_parseOrNaN wrapper.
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
    // --- Reject cases the native grammar cannot carry (empty / whitespace). ---
    // A single native token cannot be empty or contain a space, so these pin
    // that the strict parser rejects them (returns false, never a NaN-on-error).
    {
        D128 d;
        CHECK(!d128_parse("", &d), "empty string fails");
        CHECK(!d128_parse("1 ", &d), "trailing space fails");
        CHECK(!d128_parse("nan 1", &d), "space between NaN word and payload fails");
    }

    // --- Failure on a context raises INVALID_OPERATION; success does not. ---
    {
        Flags fl = flags_make();
        Context ctx = context_ieee754(&fl);
        D128 d;
        bool ok = d128_parse_ctx("not-a-number", &ctx, &d);
        CHECK(!ok && context_isSet(&ctx, EXC754_INVALID_OPERATION), "parse failure signals invalidOp");

        Flags fl2 = flags_make();
        Context ctx2 = context_ieee754(&fl2);
        ok = d128_parse_ctx("3.14", &ctx2, &d);
        CHECK(ok && !context_isSet(&ctx2, EXC754_INVALID_OPERATION), "parse success: no invalidOp");
    }

    // --- parseOrNaN never fails. ---
    CHECK(d128_isQNAN(d128_parseOrNaN("garbage")), "parseOrNaN -> qNaN on failure");
    {
        D128 v = d128_parseOrNaN("2.5");
        CHECK(d128_bitwiseEQ(v, d128_fromSignQExpCoeff(false, -1, u128(25, 0))), "parseOrNaN value");
    }

    if (failures == 0) {
        printf("parse: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "parse: %d failure(s)\n", failures);
    return 1;
}

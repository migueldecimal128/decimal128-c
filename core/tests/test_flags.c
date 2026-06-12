// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "Context.h"
#include "Flags.h"

// Phase A: Flags accumulation + the canonical letter rendering, plus the
// no-heap Context sharing semantics (a derived context shares the sink).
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

int main(void) {
    char buf[8];

    Flags f = flags_make();
    CHECK(flags_raw(&f) == 0, "fresh sink empty");

    flags_set(&f, EXC754_INEXACT);
    CHECK(flags_isSet(&f, EXC754_INEXACT), "inexact set");
    CHECK(!flags_isSet(&f, EXC754_OVERFLOW), "overflow not set");
    CHECK(flags_raw(&f) == 0x10, "raw after inexact");

    flags_set(&f, EXC754_OVERFLOW);
    CHECK(flags_raw(&f) == 0x14, "raw inexact|overflow");

    flags_clear(&f, EXC754_INEXACT);
    CHECK(!flags_isSet(&f, EXC754_INEXACT), "inexact cleared");
    CHECK(flags_raw(&f) == 0x04, "raw overflow only");

    // Letters always render in xuozi order, independent of set order.
    flags_clearAll(&f);
    flags_set(&f, EXC754_INVALID_OPERATION);
    flags_set(&f, EXC754_INEXACT);
    flags_set(&f, EXC754_DIVISION_BY_ZERO);
    int n = flags_exceptionLetters(&f, buf);
    CHECK(n == 3, "letter count");
    CHECK(strcmp(buf, "xzi") == 0, "xuozi order: got '%s'", buf);

    flags_clearAll(&f);
    CHECK(flags_raw(&f) == 0, "clearAll");
    CHECK(flags_exceptionLetters(&f, buf) == 0 && buf[0] == '\0', "no letters when empty");

    // All five letters at once.
    flags_set(&f, EXC754_INEXACT);
    flags_set(&f, EXC754_UNDERFLOW);
    flags_set(&f, EXC754_OVERFLOW);
    flags_set(&f, EXC754_DIVISION_BY_ZERO);
    flags_set(&f, EXC754_INVALID_OPERATION);
    flags_exceptionLetters(&f, buf);
    CHECK(strcmp(buf, "xuozi") == 0, "all five: got '%s'", buf);

    // flags_eq.
    Flags g = flags_make();
    CHECK(!flags_eq(&f, &g), "differing sinks not equal");
    flags_clearAll(&f);
    CHECK(flags_eq(&f, &g), "empty sinks equal");

    // Context no-heap sharing: a context and a derived context (different
    // rounding) point at the same sink; a flag raised through one is visible
    // through the other.
    Flags sink = flags_make();
    Context base = context_ieee754(&sink);
    CHECK(base.round == ROUND_TIES_TO_EVEN, "ieee754 rounding");
    CHECK(!isRoundTowardNegative(&base), "base not toward-negative");

    Context derived = context_withRounding(&base, ROUND_TOWARD_NEGATIVE);
    CHECK(derived.round == ROUND_TOWARD_NEGATIVE, "derived rounding");
    CHECK(isRoundTowardNegative(&derived), "derived toward-negative");
    CHECK(derived.flags == base.flags, "derived shares sink");

    flags_set(derived.flags, EXC754_OVERFLOW);
    CHECK(context_isSet(&base, EXC754_OVERFLOW), "raise via derived seen by base");
    CHECK(context_isOverflow(&base), "context_isOverflow");
    CHECK(!context_isUnderflow(&base), "context_isUnderflow");

    // withRoundingAndNewFlags takes a caller-owned fresh sink (no heap).
    Flags fresh = flags_make();
    Context isolated = context_withRoundingAndNewFlags(ROUND_TOWARD_ZERO, &fresh);
    CHECK(isolated.flags != base.flags, "fresh sink is independent");
    CHECK(!context_isOverflow(&isolated), "fresh sink starts empty");

    if (failures == 0) {
        printf("flags: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "flags: %d failure(s)\n", failures);
    return 1;
}

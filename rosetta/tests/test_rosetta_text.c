// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "RosettaText.h"

// Rosetta R0: unit tests for the text primitives (the one file a port
// reimplements -- flagged as the #1 transcription risk in PORTING-NOTES §7).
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
    // splitWhitespace: runs of space/tab collapse; empty tokens dropped.
    {
        RtTokens t;
        rt_splitWhitespace("  d128_add_ctx \t TIES_TO_EVEN  1.5\t2.5 -> 4.0 ", &t);
        CHECK(t.n == 6, "token count (%d)", t.n);
        CHECK(strcmp(t.tok[0], "d128_add_ctx") == 0, "tok0");
        CHECK(strcmp(t.tok[1], "TIES_TO_EVEN") == 0, "tok1");
        CHECK(strcmp(t.tok[2], "1.5") == 0, "tok2");
        CHECK(strcmp(t.tok[3], "2.5") == 0, "tok3");
        CHECK(strcmp(t.tok[4], "->") == 0, "tok4");
        CHECK(strcmp(t.tok[5], "4.0") == 0, "tok5");
        CHECK(rt_indexOf(&t, "->") == 4, "indexOf arrow");
        CHECK(rt_indexOf(&t, "nope") == -1, "indexOf absent");
    }

    // empty / whitespace-only input -> zero tokens.
    {
        RtTokens t;
        rt_splitWhitespace("   \t  ", &t);
        CHECK(t.n == 0, "all-whitespace -> 0 tokens (%d)", t.n);
        rt_splitWhitespace("", &t);
        CHECK(t.n == 0, "empty -> 0 tokens");
    }

    // single token, no surrounding space.
    {
        RtTokens t;
        rt_splitWhitespace("solo", &t);
        CHECK(t.n == 1 && strcmp(t.tok[0], "solo") == 0, "single token");
    }

    // hasPrefix.
    CHECK(rt_hasPrefix("#A20780", "#"), "hasPrefix #");
    CHECK(rt_hasPrefix("[bc92,0000]", "["), "hasPrefix [");
    CHECK(rt_hasPrefix("// comment", "//"), "hasPrefix //");
    CHECK(!rt_hasPrefix("abc", "abcd"), "hasPrefix longer than s");
    CHECK(rt_hasPrefix("abc", ""), "empty prefix");

    // trim: leading/trailing space+tab only.
    {
        char out[64];
        rt_trim("  \t hello \t ", out, sizeof out);
        CHECK(strcmp(out, "hello") == 0, "trim both ends: '%s'", out);
        rt_trim("nospace", out, sizeof out);
        CHECK(strcmp(out, "nospace") == 0, "trim no-op");
        rt_trim("   ", out, sizeof out);
        CHECK(strcmp(out, "") == 0, "trim all-space -> empty");
    }

    if (failures == 0) {
        printf("rosetta_text: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "rosetta_text: %d failure(s)\n", failures);
    return 1;
}

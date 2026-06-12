// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "RosettaDectestMaps.h"
#include "RosettaText.h"

// Rosetta R0 -- the dectest operator-coverage meta-test (Rosetta.md §6 INVARIANT).
//
// dectest has no width pre-filter (every vector is decimal128), so EVERY
// operation token in the corpus must be in exactly one of {include, exclude}.
// In neither -> undecided; in both -> contradictory. The operation token is the
// 2nd whitespace field on a test line (a line containing "->" that is not a
// directive). Quoted operands begin at field 3, so field 2 is always the bare
// operation identifier.

#ifndef DECTEST_DIR
#define DECTEST_DIR "."
#endif

static const char *const kFiles[] = {
    "_754_2019.dectest",      "decQuad.decTest",          "dqAbs.decTest",
    "dqAdd.decTest",          "dqBase.decTest",           "dqCanonical.decTest",
    "dqClass.decTest",        "dqCompare.decTest",        "dqCompareSig.decTest",
    "dqCompareTotal.decTest", "dqCompareTotalMag.decTest", "dqCopy.decTest",
    "dqCopyAbs.decTest",      "dqCopyNegate.decTest",     "dqCopySign.decTest",
    "dqDivide.decTest",       "dqDivideInt.decTest",      "dqEncode.decTest",
    "dqFMA.decTest",          "dqLogB.decTest",           "dqMax.decTest",
    "dqMaxMag.decTest",       "dqMin.decTest",            "dqMinMag.decTest",
    "dqMinus.decTest",        "dqMultiply.decTest",       "dqNextMinus.decTest",
    "dqNextPlus.decTest",     "dqPlus.decTest",           "dqQuantize.decTest",
    "dqReduce.decTest",       "dqRemainder.decTest",      "dqRemainderNear.decTest",
    "dqSameQuantum.decTest",  "dqScaleB.decTest",         "dqShift.decTest",
    "dqSubtract.decTest",     "dqToIntegral.decTest",     "exp.decTest",
    "ln.decTest",             "log10.decTest",
};

// Strip a leftmost "--" comment in place.
static void stripComment(char *s) {
    char *dd = strstr(s, "--");
    if (dd != NULL) { *dd = '\0'; }
}

int main(void) {
    int undecided = 0;
    int contradictory = 0;
    int scanned = 0;

    int fi = 0;
    int nfiles = (int)(sizeof kFiles / sizeof kFiles[0]);
    while (fi < nfiles) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", DECTEST_DIR, kFiles[fi]);
        FILE *f = fopen(path, "r");
        if (f == NULL) {
            fprintf(stderr, "coverage: cannot open %s\n", path);
            return 1;
        }
        char line[2048];
        while (fgets(line, sizeof line, f) != NULL) {
            stripComment(line);
            if (strstr(line, "->") == NULL) { continue; } // not a test case
            RtTokens t;
            rt_splitWhitespace(line, &t);
            if (t.n < 2) { continue; }
            const char *op = t.tok[1]; // <id> <op> ...
            scanned += 1;
            bool inc = dect_includeOp(op) >= 0;
            bool exc = dect_isExcluded(op);
            if (!inc && !exc) {
                fprintf(stderr, "coverage: undecided dectest operator '%s' -- add to include or exclude\n", op);
                undecided += 1;
            } else if (inc && exc) {
                fprintf(stderr, "coverage: contradictory decision for '%s'\n", op);
                contradictory += 1;
            }
        }
        fclose(f);
        fi += 1;
    }

    if (undecided != 0 || contradictory != 0) {
        fprintf(stderr, "coverage: FAIL (%d undecided, %d contradictory)\n", undecided, contradictory);
        return 1;
    }
    printf("dectest coverage: %d operation occurrences, all in exactly one of {include, exclude}\n", scanned);
    return 0;
}

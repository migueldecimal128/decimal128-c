// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "RosettaFptest.h"
#include "RosettaText.h"

// Rosetta R0 -- the fptest operator-coverage meta-test (Rosetta.md §6 INVARIANT).
//
// fp_parseLine silently drops a d128 line whose operator is not in the include
// map, so a refreshed corpus that adds an out-of-scope operator would vanish
// without a trace. This test is the loud guard: it scans every d128 line across
// the corpus and asserts each operator token resolves through fp_includeOp.
// fptest's exclude map is empty, so the partition is simply "every d128 operator
// is in include". A new undecided operator fails the build here, not silently at
// dispatch.

#ifndef FPTEST_DIR
#define FPTEST_DIR "."
#endif

static const char *kFiles[] = {
    "Decimal-Basic-Types-Inputs.fptest",
    "Decimal-Basic-Types-Intermediate.fptest",
    "Decimal-Clamping.fptest",
    "Decimal-Mul-Trailing-Zeros.fptest",
    "Decimal-Overflow-correctedByMTH.fptest",
    "Decimal-Rounding.fptest",
    "Decimal-Trailing-And-Leading-Zeros-Input.fptest",
    "Decimal-Trailing-And-Leading-Zeros-Result.fptest",
    "Decimal-Underflow.fptest",
};

// The distinct operators we expect to find -- the include map's whole domain.
static const char *kExpected[] = {"+", "-", "*", "/"};

int main(void) {
    int seen[4] = {0, 0, 0, 0}; // parallel to kExpected
    int undecided = 0;
    int scanned = 0;

    int fi = 0;
    while (fi < (int)(sizeof kFiles / sizeof kFiles[0])) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", FPTEST_DIR, kFiles[fi]);
        FILE *f = fopen(path, "r");
        if (f == NULL) {
            fprintf(stderr, "coverage: cannot open %s\n", path);
            return 1;
        }
        char line[2048];
        while (fgets(line, sizeof line, f) != NULL) {
            RtTokens t;
            rt_splitWhitespace(line, &t);
            if (t.n < 1) { continue; }
            if (!rt_hasPrefix(t.tok[0], "d128")) { continue; }
            const char *op = t.tok[0] + 4; // drop "d128"
            scanned += 1;
            if (fp_includeOp(op) < 0) {
                fprintf(stderr,
                        "coverage: undecided fptest operator '%s' -- add to the include map\n", op);
                undecided += 1;
                continue;
            }
            int j = 0;
            while (j < 4) {
                if (strcmp(op, kExpected[j]) == 0) { seen[j] = 1; }
                j += 1;
            }
        }
        fclose(f);
        fi += 1;
    }

    if (undecided != 0) {
        fprintf(stderr, "coverage: %d undecided operator occurrence(s)\n", undecided);
        return 1;
    }

    // Every include-map operator must actually appear (no dead include entries).
    int j = 0;
    int missing = 0;
    while (j < 4) {
        if (!seen[j]) {
            fprintf(stderr, "coverage: include operator '%s' never appears in the corpus\n",
                    kExpected[j]);
            missing += 1;
        }
        j += 1;
    }
    if (missing != 0) { return 1; }

    printf("fptest coverage: %d d128 operator occurrences, all in {+,-,*,/}\n", scanned);
    return 0;
}

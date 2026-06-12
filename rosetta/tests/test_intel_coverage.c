// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "RosettaIntelMaps.h"
#include "RosettaText.h"

// Rosetta R0 -- the Intel operator-coverage meta-test (Rosetta.md §6 INVARIANT).
//
// Every bid128_ operator token in readtest.in must be in EXACTLY ONE of
// {include, exclude}. In neither -> undecided (hard error: a refreshed corpus
// added an op nobody triaged). In both -> contradictory decision. Non-bid128_
// tokens are out of scope (dropped by the width pre-filter) and not partitioned.
// This proves a conscious decision exists for every decimal128 operator and
// catches corpus drift loudly at test time, not silently at dispatch.

#ifndef INTEL_DIR
#define INTEL_DIR "."
#endif

int main(void) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", INTEL_DIR, "readtest.in");
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "coverage: cannot open %s\n", path);
        return 1;
    }

    char line[2048];
    int undecided = 0;
    int contradictory = 0;
    int scanned = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        RtTokens t;
        rt_splitWhitespace(line, &t);
        if (t.n < 1) { continue; }
        const char *op = t.tok[0];
        if (!intel_inScope(op)) { continue; } // non-bid128_ -> out of scope
        scanned += 1;
        bool inc = intel_includeOp(op) >= 0;
        bool exc = intel_isExcluded(op);
        if (!inc && !exc) {
            fprintf(stderr, "coverage: undecided bid128_ operator '%s' -- add to include or exclude\n", op);
            undecided += 1;
        } else if (inc && exc) {
            fprintf(stderr, "coverage: contradictory decision for '%s' -- in BOTH include and exclude\n", op);
            contradictory += 1;
        }
    }
    fclose(f);

    if (undecided != 0 || contradictory != 0) {
        fprintf(stderr, "coverage: FAIL (%d undecided, %d contradictory occurrences)\n",
                undecided, contradictory);
        return 1;
    }
    printf("intel coverage: %d bid128_ occurrences, all in exactly one of {include, exclude}\n", scanned);
    return 0;
}

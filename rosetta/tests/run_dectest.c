// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "RosettaCase.h"
#include "RosettaDectest.h"
#include "RosettaRunner.h"

// Rosetta R0: load every dectest corpus file via fopen, parse the precision-34
// included vectors to RosettaCases (the parser is stateful -- directives
// accumulate a per-file env), run them all, and assert zero failures. The 160
// per-line skips (RosettaDectestSkips) are expected. (Target: 12388 passed /
// 160 skipped.) Validates the stateful directive parser, the `#`/precision/
// rounding vector filters, the quoted-operand tokenizer, the DPD `#` dialect,
// and the dectest value-only flag leniency in RosettaCompare.

#ifndef DECTEST_DIR
#define DECTEST_DIR "."
#endif

#define MAX_CASES 16384

// The corpus file list (RosettaDectestMaps.corpusFiles).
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

// Parse one file (resetting the directive env) appending cases from `n`.
static int loadFile(const char *path, RosettaCase *cases, int start, int cap) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_dectest: cannot open %s\n", path);
        return -1;
    }
    DectestEnv env;
    dt_resetEnv(&env);
    char line[2048];
    int n = start;
    while (fgets(line, sizeof line, f) != NULL && n < cap) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (dt_parseLine(&env, line, &cases[n])) { n += 1; }
    }
    fclose(f);
    return n;
}

int main(void) {
    RosettaCase *cases = malloc((size_t)MAX_CASES * sizeof *cases);
    if (cases == NULL) {
        fprintf(stderr, "run_dectest: out of memory\n");
        return 1;
    }

    int n = 0;
    int fi = 0;
    int nfiles = (int)(sizeof kFiles / sizeof kFiles[0]);
    while (fi < nfiles) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", DECTEST_DIR, kFiles[fi]);
        n = loadFile(path, cases, n, MAX_CASES);
        if (n < 0) { free(cases); return 1; }
        if (n >= MAX_CASES) {
            fprintf(stderr, "run_dectest: case cap %d reached -- raise MAX_CASES\n", MAX_CASES);
            free(cases);
            return 1;
        }
        fi += 1;
    }

    RosettaOutcome out = rrun_run(cases, n);
    printf("dectest: %d cases -> %d passed, %d failed, %d skipped\n",
           n, out.passed, out.failed, out.skipped);
    free(cases);

    if (n == 0) {
        fprintf(stderr, "run_dectest: no cases parsed (loader/path problem)\n");
        return 1;
    }
    if (out.failed != 0) {
        fprintf(stderr, "run_dectest: FAIL (failed=%d)\n", out.failed);
        return 1;
    }
    return 0;
}

// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "RosettaCase.h"
#include "RosettaIntel.h"
#include "RosettaRunner.h"

// Rosetta R0: load Intel readtest.in via fopen, parse the included bid128_ lines
// to RosettaCases, run them, and assert zero failures (the 43 per-line skips
// from RosettaIntelSkips are expected, not a failure). Validates the full intel
// surface: decode ([hex]BID), dispatch (incl. the convert/abs/copySign/apply
// arms), the §8 expectation-normalize, and the per-line vector filter.

#ifndef INTEL_DIR
#define INTEL_DIR "."
#endif

#define MAX_CASES 16384

static int loadFile(const char *path, RosettaCase *cases, int cap) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_intel: cannot open %s\n", path);
        return -1;
    }
    char line[2048];
    int n = 0;
    while (fgets(line, sizeof line, f) != NULL && n < cap) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (ic_parseLine(line, &cases[n])) { n += 1; }
    }
    fclose(f);
    return n;
}

int main(int argc, char **argv) {
    const char *file = (argc > 1) ? argv[1] : "readtest.in";
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", INTEL_DIR, file);

    RosettaCase *cases = malloc((size_t)MAX_CASES * sizeof *cases);
    if (cases == NULL) {
        fprintf(stderr, "run_intel: out of memory\n");
        return 1;
    }

    int n = loadFile(path, cases, MAX_CASES);
    if (n < 0) { free(cases); return 1; }
    if (n >= MAX_CASES) {
        fprintf(stderr, "run_intel: case cap %d reached -- raise MAX_CASES\n", MAX_CASES);
        free(cases);
        return 1;
    }

    RosettaOutcome out = rrun_run(cases, n);
    printf("intel %s: %d cases -> %d passed, %d failed, %d skipped\n",
           file, n, out.passed, out.failed, out.skipped);
    free(cases);

    if (n == 0) {
        fprintf(stderr, "run_intel: no cases parsed (loader/path/filter problem)\n");
        return 1;
    }
    if (out.failed != 0) {
        fprintf(stderr, "run_intel: FAIL (failed=%d)\n", out.failed);
        return 1;
    }
    return 0;
}

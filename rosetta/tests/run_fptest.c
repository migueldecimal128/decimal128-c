// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "RosettaCase.h"
#include "RosettaFptest.h"
#include "RosettaRunner.h"

// Rosetta R0: load an fptest corpus file via fopen, parse the d128 lines to
// RosettaCases, run them through the harness, and assert zero failures and zero
// skips. fptest carries only the four arithmetic operators -- all wired in
// Phase D -- so nothing is skipped; the trap-unwrap / u-strip / `#`-result
// quirk steps (Rosetta.md §8) live in RosettaCompare's fptest path.

#ifndef FPTEST_DIR
#define FPTEST_DIR "."
#endif

#define MAX_CASES 8192

static RosettaCase g_cases[MAX_CASES];

static int loadFile(const char *path, RosettaCase *cases, int cap) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_fptest: cannot open %s\n", path);
        return -1;
    }
    char line[2048];
    int n = 0;
    while (fgets(line, sizeof line, f) != NULL && n < cap) {
        // Strip trailing newline(s); CRLF-safe (PORTING-NOTES §7).
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (fp_parseLine(line, &cases[n])) { n += 1; }
    }
    fclose(f);
    return n;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: run_fptest <file.fptest>\n");
        return 2;
    }
    const char *file = argv[1];
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", FPTEST_DIR, file);

    int n = loadFile(path, g_cases, MAX_CASES);
    if (n < 0) { return 1; }

    RosettaOutcome out = rrun_run(g_cases, n);
    printf("fptest %s: %d cases -> %d passed, %d failed, %d skipped\n",
           file, n, out.passed, out.failed, out.skipped);

    if (n == 0) {
        fprintf(stderr, "run_fptest: no cases parsed (loader/path/filter problem)\n");
        return 1;
    }
    if (out.failed != 0 || out.skipped != 0) {
        fprintf(stderr, "run_fptest: FAIL (failed=%d, skipped=%d)\n", out.failed, out.skipped);
        return 1;
    }
    return 0;
}

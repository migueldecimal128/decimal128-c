// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "RosettaCase.h"
#include "RosettaNative.h"
#include "RosettaRunner.h"

// Rosetta R0: load a native corpus file via fopen, parse to RosettaCases, run
// them through the harness, and assert zero failures and zero skips (native is
// strict: no skip filters). This proves the whole pipeline end to end --
// loader -> parser -> dialect decode -> dispatch -> reconcile -- on real
// vectors, with the Phase B predicate arms.

#ifndef NATIVE_DIR
#define NATIVE_DIR "."
#endif

// Loads every case in the file into *out (grown as needed; the D48 sweep files
// hold 12k-16k cases). Returns the count, or -1 on an I/O or allocation error.
static int loadFile(const char *path, RosettaCase **out) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_native: cannot open %s\n", path);
        return -1;
    }
    int cap = 1024;
    RosettaCase *cases = malloc((size_t)cap * sizeof *cases);
    if (cases == NULL) {
        fclose(f);
        fprintf(stderr, "run_native: out of memory\n");
        return -1;
    }
    char line[2048];
    int n = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        // Strip the trailing newline(s); CRLF-safe (PORTING-NOTES §7).
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (n == cap) {
            cap *= 2;
            RosettaCase *grown = realloc(cases, (size_t)cap * sizeof *cases);
            if (grown == NULL) {
                free(cases);
                fclose(f);
                fprintf(stderr, "run_native: out of memory\n");
                return -1;
            }
            cases = grown;
        }
        if (np_parseLine(line, &cases[n])) { n += 1; }
    }
    fclose(f);
    *out = cases;
    return n;
}

int main(int argc, char **argv) {
    const char *file = (argc > 1) ? argv[1] : "nonfinite.txt";
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", NATIVE_DIR, file);

    RosettaCase *cases = NULL;
    int n = loadFile(path, &cases);
    if (n < 0) { return 1; }

    RosettaOutcome out = rrun_run(cases, n);
    free(cases);
    printf("native %s: %d cases -> %d passed, %d failed, %d skipped\n",
           file, n, out.passed, out.failed, out.skipped);

    if (n == 0) {
        fprintf(stderr, "run_native: no cases parsed (loader/path problem)\n");
        return 1;
    }
    if (out.failed != 0 || out.skipped != 0) {
        fprintf(stderr, "run_native: FAIL (failed=%d, skipped=%d)\n", out.failed, out.skipped);
        return 1;
    }
    return 0;
}

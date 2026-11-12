// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "RosettaCase.h"
#include "RosettaDectest.h"
#include "RosettaFptest.h"
#include "RosettaIntel.h"
#include "RosettaNative.h"
#include "RosettaReport.h"
#include "RosettaRunner.h"
#include "RosettaShared.h"

// The Rosetta corpus runner (RosettaHarnessAlignmentWorkOrder.md). Built twice:
// run_rosetta (the core, runner "core") and run_rosetta_pub (the public API,
// runner "wrapper").
//
//   run_rosetta <dectest|fptest|intel>       every file files.index lists, then
//                                            the source total
//   run_rosetta native <file>                one native file (one ctest each)
//   run_rosetta native --selection <files>   the native files CMake selected
//                                            (native.index minus native.exclude)
//                                            must be exactly expected.tsv's rows
//
// Each file's counts must equal its expected.tsv row and no case may fail; the
// exit code says so. Output is the shared ROSETTA report (RosettaReport.h).

#ifndef ROSETTA_DATA_DIR
#define ROSETTA_DATA_DIR "."
#endif

// Every case in one corpus file, into *out (grown as needed). Returns the
// count, or -1 on an I/O or allocation error.
static int loadFile(const char *source, const char *file, RosettaCase **out) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s/%s", ROSETTA_DATA_DIR, source, file);
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "run_rosetta: cannot open %s\n", path);
        return -1;
    }
    int cap = 1024;
    RosettaCase *cases = malloc((size_t)cap * sizeof *cases);
    if (cases == NULL) {
        fclose(f);
        fprintf(stderr, "run_rosetta: out of memory\n");
        return -1;
    }
    DectestEnv env;
    dt_resetEnv(&env);  // dectest directives accumulate per file
    char line[2048];
    int n = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) { line[--len] = '\0'; }
        if (n == cap) {
            cap *= 2;
            RosettaCase *grown = realloc(cases, (size_t)cap * sizeof *cases);
            if (grown == NULL) {
                free(cases);
                fclose(f);
                fprintf(stderr, "run_rosetta: out of memory\n");
                return -1;
            }
            cases = grown;
        }
        bool got = false;
        if (strcmp(source, "dectest") == 0) {
            got = dt_parseLine(&env, line, &cases[n]);
        } else if (strcmp(source, "fptest") == 0) {
            got = fp_parseLine(line, &cases[n]);
        } else if (strcmp(source, "intel") == 0) {
            got = ic_parseLine(line, &cases[n]);
        } else {
            got = np_parseLine(line, &cases[n]);
        }
        if (got) { n += 1; }
    }
    fclose(f);
    *out = cases;
    return n;
}

static int runFile(RosettaReport *rep, const char *source, const char *file) {
    RosettaCase *cases = NULL;
    int n = loadFile(source, file, &cases);
    if (n < 0) { return 1; }
    RosettaOutcome out = rrun_run(cases, n);
    free(cases);
    rrep_file(rep, file, &out);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: run_rosetta <dectest|fptest|intel> | native <file> | native --selection <files>\n");
        return 2;
    }
    const char *source = argv[1];
    RosettaReport rep;

    if (strcmp(source, "native") == 0) {
        rrep_init(&rep, "native");
        if (argc >= 3 && strcmp(argv[2], "--selection") == 0) {
            rrep_checkSelection(&rep, (const char *const *)&argv[3], argc - 3);
            return rrep_exitCode(&rep, false);
        }
        if (argc != 3) {
            fprintf(stderr, "run_rosetta native: one file\n");
            return 2;
        }
        if (runFile(&rep, "native", argv[2]) != 0) { return 1; }
        return rrep_exitCode(&rep, true);
    }

    if (strcmp(source, "dectest") != 0 && strcmp(source, "fptest") != 0 && strcmp(source, "intel") != 0) {
        fprintf(stderr, "run_rosetta: unknown source '%s'\n", source);
        return 2;
    }
    rrep_init(&rep, source);
    int nfiles = rshared_fileCount(source);
    int i = 0;
    while (i < nfiles) {
        if (runFile(&rep, source, rshared_file(source, i)) != 0) { return 1; }
        i += 1;
    }
    rrep_finish(&rep);
    return rrep_exitCode(&rep, true);
}

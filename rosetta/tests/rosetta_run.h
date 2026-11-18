// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_ROSETTA_RUN_H
#define DECIMAL128C_ROSETTA_RUN_H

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

// The Rosetta corpus runner body (RosettaHarnessAlignmentWorkOrder.md), shared
// by test_rosetta_runner.c (the core, runner "core") and test_wrapper_rosetta.c
// (the public API, runner "wrapper"). Each test returns an exit code: every
// file's counts must equal its expected.tsv row and no case may fail. Output is
// the shared ROSETTA report (RosettaReport.h).
//
//   <exe> <dectest|fptest|intel>       every file files.index lists, then the
//                                      source total
//   <exe> native <file>                one native file (one ctest each)
//   <exe> native --selection <files>   the native files CMake selected
//                                      (native.index minus native.exclude) must
//                                      be exactly expected.tsv's rows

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
        fprintf(stderr, "rosetta: cannot open %s\n", path);
        return -1;
    }
    int cap = 1024;
    RosettaCase *cases = malloc((size_t)cap * sizeof *cases);
    if (cases == NULL) {
        fclose(f);
        fprintf(stderr, "rosetta: out of memory\n");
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
                fprintf(stderr, "rosetta: out of memory\n");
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

// The source's files (files.index), each checked, then the source total.
static int runSource(const char *source) {
    RosettaReport rep;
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

// One native file, checked against its own row.
static int runNativeFile(const char *file) {
    RosettaReport rep;
    rrep_init(&rep, "native");
    if (runFile(&rep, "native", file) != 0) { return 1; }
    return rrep_exitCode(&rep, true);
}

// The native files CMake selected must be exactly expected.tsv's rows.
static int checkNativeSelection(const char *const *files, int n) {
    RosettaReport rep;
    rrep_init(&rep, "native");
    rrep_checkSelection(&rep, files, n);
    return rrep_exitCode(&rep, false);
}

// The argument the native tests take (set by main).
static int nativeArgc = 0;
static char **nativeArgv = NULL;

// Dispatches `<exe> <source>` / `<exe> native <file>` / `<exe> native
// --selection <files>` to the named tests.
static int rosettaMain(int argc, char **argv, int (*dectest)(void), int (*fptest)(void), int (*intel)(void),
                       int (*selection)(void), int (*native)(void)) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <dectest|fptest|intel> | native <file> | native --selection <files>\n", argv[0]);
        return 2;
    }
    nativeArgc = argc - 2;
    nativeArgv = &argv[2];
    if (strcmp(argv[1], "dectest") == 0) { return dectest(); }
    if (strcmp(argv[1], "fptest") == 0) { return fptest(); }
    if (strcmp(argv[1], "intel") == 0) { return intel(); }
    if (strcmp(argv[1], "native") == 0) {
        if (argc >= 3 && strcmp(argv[2], "--selection") == 0) {
            nativeArgc = argc - 3;
            nativeArgv = &argv[3];
            return selection();
        }
        if (argc != 3) {
            fprintf(stderr, "%s native: one file\n", argv[0]);
            return 2;
        }
        return native();
    }
    fprintf(stderr, "%s: unknown source '%s'\n", argv[0], argv[1]);
    return 2;
}

#endif

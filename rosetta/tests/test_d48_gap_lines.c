// SPDX-License-Identifier: MIT
// D48 gap-line identity (D48CWorkOrder.md Phase 4 gate; Swift TestD48GapLines).
// The D48 files in resources/rosetta/native comment out each line the D48
// configuration doesn't get right, recording the reference D48 answer:
//   // gap: <line with the correct result> | d48: <D48 result>
//   // pow-cohort: ...   // compound-1+x: ...   (punchlist bugs, same note shape)
// C must give exactly the recorded D48 answer on every such line (bitwise: value
// and cohort). A difference -- including a line C now gets right -- is a bug in
// one of the ports. pown and compound are the exception: C computes them as Go's
// math/decimal does (MultiPrecisionPowers.c), correctly rounded, not in D48, so on their lines C
// must give the line's own result, the correct one, and never the D48 answer;
// so must pow where it hands an integral y to pown.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "D128.h"
#include "D128Compound.h"
#include "D128Exp.h"
#include "D128Log.h"
#include "D128Parse.h"
#include "D128Pow.h"
#include "D128Pown.h"
#include "D128Print.h"
#include "D128Rootn.h"
#include "D128ToIntegral.h"
#include "D128LogP1ExpM1.h"
#include "Round.h"

#ifndef NATIVE_DIR
#define NATIVE_DIR "."
#endif

static int failures = 0;

static bool parseMode(const char *s, Round *out) {
    static const struct {
        const char *name;
        Round mode;
    } MODES[] = {{"TIES_TO_EVEN", ROUND_TIES_TO_EVEN}, {"TIES_TO_AWAY", ROUND_TIES_TO_AWAY},
                 {"TOWARD_ZERO", ROUND_TOWARD_ZERO},   {"TOWARD_POSITIVE", ROUND_TOWARD_POSITIVE},
                 {"TOWARD_NEGATIVE", ROUND_TOWARD_NEGATIVE}, {"AWAY_FROM_ZERO", ROUND_AWAY_FROM_ZERO},
                 {"05_UP", ROUND_05_UP}};
    for (size_t i = 0; i < sizeof MODES / sizeof MODES[0]; i++) {
        if (strcmp(s, MODES[i].name) == 0) {
            *out = MODES[i].mode;
            return true;
        }
    }
    return false;
}

static D128 parseOrDie(const char *s) {
    D128 d;
    if (!d128_parse(s, &d)) {
        fprintf(stderr, "bad operand %s\n", s);
        exit(2);
    }
    return d;
}

static int parseInt(const char *s) {
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if ((*end != '\0') || (v < -2147483647L - 1) || (v > 2147483647L)) {
        fprintf(stderr, "bad n %s\n", s);
        exit(2);
    }
    return (int)v;
}

// Run one native-dialect line's operation through the core `_rnd` entry.
static D128 evaluate(const char *op, Round mode, char **args) {
    D128 x = parseOrDie(args[0]);
    if (strcmp(op, "d128_exp_ctx") == 0) { return d128_exp_rnd(x, mode); }
    if (strcmp(op, "d128_exp10_ctx") == 0) { return d128_exp10_rnd(x, mode); }
    if (strcmp(op, "d128_ln_ctx") == 0) { return d128_ln_rnd(x, mode); }
    if (strcmp(op, "d128_log10_ctx") == 0) { return d128_log10_rnd(x, mode); }
    if (strcmp(op, "d128_pow_ctx") == 0) { return d128_pow_rnd(x, parseOrDie(args[1]), mode); }
    if (strcmp(op, "d128_pown_ctx") == 0) { return d128_pown_rnd(x, parseInt(args[1]), mode); }
    if (strcmp(op, "d128_rootn_ctx") == 0) { return d128_rootn_rnd(x, parseInt(args[1]), mode); }
    if (strcmp(op, "d128_compound_ctx") == 0) { return d128_compound_rnd(x, parseInt(args[1]), mode); }
    if (strcmp(op, "d128_lnp1_ctx") == 0) { return d128_lnp1_rnd(x, mode); }
    if (strcmp(op, "d128_log2p1_ctx") == 0) { return d128_log2p1_rnd(x, mode); }
    if (strcmp(op, "d128_log10p1_ctx") == 0) { return d128_log10p1_rnd(x, mode); }
    if (strcmp(op, "d128_expm1_ctx") == 0) { return d128_expm1_rnd(x, mode); }
    if (strcmp(op, "d128_exp10m1_ctx") == 0) { return d128_exp10m1_rnd(x, mode); }
    fprintf(stderr, "unknown op %s\n", op);
    exit(2);
}

static const char *const TAGS[3] = {"gap", "pow-cohort", "compound-1+x"};

// The lines C no longer computes in D48 (see the top of the file): pown,
// compound, and pow with an integral y that fits an int, which pow hands to pown.
static bool correctlyRounded(const char *op, char **args) {
    if ((strcmp(op, "d128_pown_ctx") == 0) || (strcmp(op, "d128_compound_ctx") == 0)) {
        return true;
    }
    if (strcmp(op, "d128_pow_ctx") == 0) {
        D128 y = parseOrDie(args[1]);
        if (!d128_isExactIntegral(y)) {
            return false;
        }
        int64_t n = d128_toInt64TowardZero_ctxnull(y, NULL);
        return (n > (int64_t)INT32_MIN) && (n <= (int64_t)INT32_MAX);
    }
    return false;
}

static void checkFile(const char *file) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", NATIVE_DIR, file);
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "cannot open %s\n", path);
        exit(2);
    }
    int counts[3] = {0, 0, 0};
    int diffs = 0;
    int corrected = 0; // lines checked against the correct result (correctlyRounded)
    char line[1024];
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, "// ", 3) != 0) { continue; }
        char *colon = strchr(line, ':');
        char *bar = strstr(line, " | d48: ");
        if ((colon == NULL) || (bar == NULL)) { continue; }
        int tag = -1;
        for (int i = 0; i < 3; i++) {
            size_t n = strlen(TAGS[i]);
            if (((size_t)(colon - (line + 3)) == n) && (strncmp(line + 3, TAGS[i], n) == 0)) { tag = i; }
        }
        if (tag < 0) { continue; }
        char original[1024];
        strcpy(original, line);
        const char *d48Text = bar + 8;
        *bar = '\0';
        char *tok[16];
        int nt = 0;
        for (char *p = strtok(colon + 1, " "); (p != NULL) && (nt < 16); p = strtok(NULL, " ")) { tok[nt++] = p; }
        int arrow = 2;
        while ((arrow < nt) && (strcmp(tok[arrow], "->") != 0)) { arrow++; }
        Round mode;
        if ((nt < 4) || (arrow >= nt) || !parseMode(tok[1], &mode)) {
            fprintf(stderr, "bad note line: %s\n", original);
            exit(2);
        }
        D128 got = evaluate(tok[0], mode, &tok[2]);
        counts[tag] += 1;
        bool exactGo = correctlyRounded(tok[0], &tok[2]);
        corrected += exactGo;
        if ((arrow + 1 >= nt) && exactGo) {
            fprintf(stderr, "bad note line: %s\n", original);
            exit(2);
        }
        const char *want = exactGo ? tok[arrow + 1] : d48Text;
        if (!d128_bitwiseEQ(got, parseOrDie(want))) {
            diffs += 1;
            if (diffs <= 20) {
                char buf[64];
                d128_format(got, FORMAT_AUTO, buf);
                fprintf(stderr, "    %s | c: %s\n", original, buf);
            }
        }
    }
    fclose(f);
    printf("=== %s recorded D48 answers: gap %d, pow-cohort %d, compound-1+x %d; "
           "%d lines (pown, compound, pow by pown) against the correct result; %d differ ===\n",
           file, counts[0], counts[1], counts[2], corrected, diffs);
    if (diffs != 0) {
        failures++;
        fprintf(stderr, "FAIL %s: %d lines where C differs from the expected answer\n", file, diffs);
    }
    if (counts[0] == 0) {
        failures++;
        fprintf(stderr, "FAIL %s: no gap lines found\n", file);
    }
}

static void test_everyRecordedD48AnswerMatches(void) {
    checkFile("transcendental_sweep.txt");
    checkFile("transcendental_stress.txt");
    checkFile("transcendental_pown_rootn.txt");
    checkFile("transcendental_rootn_sweep.txt");
    checkFile("transcendental_expm1.txt");
    checkFile("transcendental_pow.txt");
}

int main(void) {
    test_everyRecordedD48AnswerMatches();
    if (failures != 0) {
        fprintf(stderr, "test_d48_gap_lines: %d failures\n", failures);
    } else {
        printf("test_d48_gap_lines: OK\n");
    }
    return failures != 0;
}

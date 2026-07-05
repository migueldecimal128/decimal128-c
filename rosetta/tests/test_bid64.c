// SPDX-License-Identifier: MIT
//
// Decimal64 (BID) decode oracle. Validates d128_from_bid64 against the Intel
// readtest.in reference bid64_to_bid128 conversion vectors: widening decimal64
// -> decimal128 is exact (decimal64 is a strict subset of decimal128), so the
// expected bid128 result decoded through the proven d128_from_bid128 must be
// bitwise-equal to what d128_from_bid64 produces.
//
// Two NaN classes are intentionally NOT matched:
//   1. Signaling-NaN inputs -- bid64_to_bid128 is a convertFormat op that quiets
//      an sNaN to qNaN and raises INVALID. Every such vector has a nonzero flag
//      register, so gating on flags == 0 excludes them.
//   2. Quiet-NaN inputs with a canonical nonzero payload (skipCases). libbid
//      left-justifies the NaN payload (x10^18) when widening; we consider that a
//      libbid bug and preserve the raw payload (as bid128Decode does). Raw
//      NaN-payload decode is covered by core test_serde.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "D128.h"
#include "D128SerdeBid.h"

#ifndef INTEL_DIR
#define INTEL_DIR "."
#endif

static int failures = 0;

// bid64_to_bid128 operands whose expected result left-justifies the NaN payload
// (the suspected libbid bug). The 16-hex operand text, without brackets.
static const char *skipCases[] = {
    "7c00000000000001", "7c00000100000000", "7c00003b9aca0000", "7cf0000000000001",
    "fc00000000000001", "fc00000100000000", "fcf0000000000001",
};

static bool isSkipped(const char *op16) {
    for (size_t i = 0; i < sizeof skipCases / sizeof skipCases[0]; i++) {
        if (strcmp(op16, skipCases[i]) == 0) {
            return true;
        }
    }
    return false;
}

static bool parseHexN(const char *s, int n, uint64_t *out) {
    uint64_t v = 0;
    for (int i = 0; i < n; i++) {
        char c = s[i];
        uint64_t d;
        if (c >= '0' && c <= '9') {
            d = (uint64_t)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            d = (uint64_t)(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            d = (uint64_t)(c - 'A' + 10);
        } else {
            return false;
        }
        v = (v << 4) | d;
    }
    *out = v;
    return true;
}

int main(void) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", INTEL_DIR, "readtest.in");
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        fprintf(stderr, "test_bid64: cannot open %s\n", path);
        return 1;
    }

    char line[1024];
    char op[32];
    char res[64];
    int checked = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        int rnd;
        unsigned int flags;
        // <func> <rnd> [<op16>] [<res32>] <flags>
        if (sscanf(line, "bid64_to_bid128 %d [%31[0-9a-fA-F]] [%63[0-9a-fA-F]] %x",
                   &rnd, op, res, &flags) != 4) {
            continue;
        }
        if (strlen(op) != 16 || strlen(res) != 32) {
            continue;
        }
        // (1) convertFormat signaled (sNaN -> qNaN + invalid): raw decode differs.
        if (flags != 0) {
            continue;
        }
        // (2) libbid NaN-payload left-justify bug: preserve raw payload instead.
        if (isSkipped(op)) {
            continue;
        }

        uint64_t bid64, hi, lo;
        if (!parseHexN(op, 16, &bid64)) { continue; }
        if (!parseHexN(res, 16, &hi) || !parseHexN(res + 16, 16, &lo)) { continue; }

        U128 expectedBits = {.dw0 = (int64_t)lo, .dw1 = (int64_t)hi};
        D128 expected = d128_from_bid128(expectedBits);
        D128 decoded = d128_from_bid64((int64_t)bid64);

        if (!d128_bitwiseEQ(decoded, expected)) {
            failures++;
            fprintf(stderr, "FAIL bid64_to_bid128 [%s] -> [%s]: got %llx:%llx want %llx:%llx\n",
                    op, res,
                    (unsigned long long)decoded.ubdHi64, (unsigned long long)decoded.ubdLo64,
                    (unsigned long long)expected.ubdHi64, (unsigned long long)expected.ubdLo64);
        }
        checked++;
    }
    fclose(f);

    // 173 bid64_to_bid128 lines minus 14 sNaN (flag 01) minus 7 skipCases leaves
    // 152 exact widening vectors. Guard against silently checking none.
    if (checked < 150) {
        fprintf(stderr, "test_bid64: only checked %d vectors (expected ~152)\n", checked);
        return 1;
    }
    if (failures == 0) {
        printf("test_bid64: %d bid64_to_bid128 vectors passed\n", checked);
        return 0;
    }
    fprintf(stderr, "test_bid64: %d failure(s) of %d checked\n", failures, checked);
    return 1;
}

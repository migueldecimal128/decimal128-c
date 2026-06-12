// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdio.h>

#include "Residue.h"
#include "Round.h"

// Phase A: the Round bit-tables. Each is checked against an INDEPENDENT
// reference written from the documented truth tables (Round.swift), not the
// same packed lookup -- so a transcription error in the table is caught rather
// than mirrored.
static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

// Map a (rounding, sign) pair to the equivalent magnitude-space direction:
// the two directional rules swap on a negative sign, the three sign-symmetric
// rules are unchanged.
static Round refForMagnitude(Round rounding, bool sign) {
    if (sign && rounding == ROUND_TOWARD_POSITIVE) { return ROUND_TOWARD_NEGATIVE; }
    if (sign && rounding == ROUND_TOWARD_NEGATIVE) { return ROUND_TOWARD_POSITIVE; }
    return rounding;
}

// Reference: does a positive magnitude with this discarded residue round up?
static bool refNeedsRoundUp(Round rounding, bool sign, bool isOdd, Residue residue) {
    Round m = refForMagnitude(rounding, sign);
    if (residue == RESIDUE_EXACT) { return false; }
    if (m == ROUND_TIES_TO_EVEN) {
        if (residue == RESIDUE_GT_HALF) { return true; }
        if (residue == RESIDUE_HALF) { return isOdd; }
        return false; // LT_HALF
    }
    if (m == ROUND_TIES_TO_AWAY) {
        return residue == RESIDUE_HALF || residue == RESIDUE_GT_HALF;
    }
    if (m == ROUND_TOWARD_ZERO) { return false; }
    if (m == ROUND_TOWARD_POSITIVE) { return true; } // any nonzero residue grows magnitude
    // ROUND_TOWARD_NEGATIVE on a positive magnitude -> truncate toward zero.
    return false;
}

static bool refOverflowsToInfinity(Round r, bool sign) {
    if (r == ROUND_TIES_TO_EVEN || r == ROUND_TIES_TO_AWAY) { return true; }
    if (r == ROUND_TOWARD_ZERO) { return false; }
    if (r == ROUND_TOWARD_POSITIVE) { return !sign; }
    return sign; // ROUND_TOWARD_NEGATIVE
}

static bool refUnderflowsToZero(Round r, bool sign) {
    if (r == ROUND_TIES_TO_EVEN || r == ROUND_TIES_TO_AWAY || r == ROUND_TOWARD_ZERO) {
        return true;
    }
    if (r == ROUND_TOWARD_POSITIVE) { return sign; }
    return !sign; // ROUND_TOWARD_NEGATIVE
}

int main(void) {
    const Round all[5] = {
        ROUND_TIES_TO_EVEN, ROUND_TIES_TO_AWAY, ROUND_TOWARD_ZERO,
        ROUND_TOWARD_POSITIVE, ROUND_TOWARD_NEGATIVE
    };
    const Residue residues[4] = {
        RESIDUE_EXACT, RESIDUE_LT_HALF, RESIDUE_HALF, RESIDUE_GT_HALF
    };

    int i = 0;
    while (i < 5) {
        Round r = all[i];
        int s = 0;
        while (s < 2) {
            bool sign = (s == 1);
            CHECK(roundingOverflowsToInfinity(r, sign) == refOverflowsToInfinity(r, sign),
                  "overflow r=%d sign=%d", r, sign);
            CHECK(roundingUnderflowsToZero(r, sign) == refUnderflowsToZero(r, sign),
                  "underflow r=%d sign=%d", r, sign);
            int o = 0;
            while (o < 2) {
                bool isOdd = (o == 1);
                int k = 0;
                while (k < 4) {
                    Residue res = residues[k];
                    bool got = needsRoundUp(r, sign, isOdd, res);
                    bool exp = refNeedsRoundUp(r, sign, isOdd, res);
                    CHECK(got == exp, "needsRoundUp r=%d sign=%d odd=%d res=%d: got %d exp %d",
                          r, sign, isOdd, res, got, exp);
                    k += 1;
                }
                o += 1;
            }
            s += 1;
        }
        i += 1;
    }

    // A couple of explicit anchors, in case both implementations were wrong the
    // same way above.
    CHECK(needsRoundUp(ROUND_TIES_TO_EVEN, false, false, RESIDUE_HALF) == false,
          "ties-even, half, even digit -> down");
    CHECK(needsRoundUp(ROUND_TIES_TO_EVEN, false, true, RESIDUE_HALF) == true,
          "ties-even, half, odd digit -> up");
    CHECK(needsRoundUp(ROUND_TOWARD_ZERO, false, true, RESIDUE_GT_HALF) == false,
          "toward-zero never rounds up");
    CHECK(roundingOverflowsToInfinity(ROUND_TOWARD_POSITIVE, false) == true,
          "+inf overflow on positive");
    CHECK(roundingOverflowsToInfinity(ROUND_TOWARD_POSITIVE, true) == false,
          "+inf overflow on negative -> max finite");

    if (failures == 0) {
        printf("round: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "round: %d failure(s)\n", failures);
    return 1;
}

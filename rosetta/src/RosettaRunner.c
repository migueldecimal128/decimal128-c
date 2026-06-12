// SPDX-License-Identifier: MIT
#include "RosettaRunner.h"

#include <stdio.h>

#include "Context.h"
#include "Flags.h"
#include "RosettaCanonicalOp.h"
#include "RosettaCompare.h"
#include "RosettaDispatch.h"
#include "RosettaRender.h"

static const char *sourceName(Source s) {
    switch (s) {
    case SRC_FPTEST: return "fptest";
    case SRC_INTEL: return "intel";
    case SRC_DECTEST: return "dectest";
    case SRC_NATIVE: return "native";
    }
    return "?";
}

#define FAILURE_CAP 40

RosettaOutcome rrun_run(const RosettaCase *cases, int n) {
    RosettaOutcome out = {0, 0, 0};
    int printed = 0;
    int i = 0;
    while (i < n) {
        const RosettaCase *tc = &cases[i];
        // Skip filters: intel/dectest per-line skips are not ported yet; native
        // has none. So nothing is filtered here in R0.
        Flags fl = flags_make();
        Context ctx = context_make(rr_roundFromName(tc->rounding), &fl);
        DispatchResult dr = rdisp_run(tc, &ctx);
        if (!dr.supported) {
            out.skipped += 1;
        } else {
            Verdict v = rcmp_reconcile(tc, &dr.observed, &dr.expected, &ctx);
            // Ladder-sibling consistency (§8) applies only to D128-returning ops;
            // the predicate arms return Bool, so there are no siblings here. The
            // sibling check lands with the D128 arithmetic arms (Phase D).
            if (v.pass) {
                out.passed += 1;
            } else {
                out.failed += 1;
                if (printed < FAILURE_CAP) {
                    fprintf(stderr, "[%s] %s: %s\n  %s\n",
                            sourceName(tc->source), op_name(tc->canonicalOp), tc->text, v.detail);
                    printed += 1;
                }
            }
        }
        i += 1;
    }
    return out;
}

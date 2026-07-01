// SPDX-License-Identifier: MIT
#include "RosettaRunner.h"

#include <stdio.h>

#include "Context.h"
#include "Flags.h"
#include "RosettaCanonicalOp.h"
#include "RosettaCompare.h"
#include "RosettaDispatch.h"
#include "RosettaDectestSkips.h"
#include "RosettaIntelSkips.h"
#include "RosettaRender.h"
#include "RosettaSiblings.h"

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
        // Per-line vector filters (§8): intel + dectest per-line skips; native/
        // fptest have none.
        if (intel_skips(tc) || dect_skips(tc)) {
            out.skipped += 1;
        } else {
            Flags fl = flags_make();
            Context ctx = context_make(rr_roundFromName(tc->rounding), &fl);
            DispatchResult dr = rdisp_run(tc, &ctx);
            if (!dr.supported) {
                out.skipped += 1;
            } else {
                Verdict v = rcmp_reconcile(tc, &dr.observed, &dr.expected, &ctx);
                // Ladder-sibling consistency (§8, source-independent): for
                // D128-returning ops, the no-flag-sink _rnd/_tte/quiet siblings
                // must be bit-identical to the _ctx result. Additive -- it cannot
                // mask a corpus mismatch, only surface a forwarding/rounding bug.
                char sibDetail[256];
                int sibFails = 0;
                if (dr.observed.kind == RV_DEC) {
                    sibFails = rsib_check(tc, dr.observed.dec, sibDetail, sizeof sibDetail);
                }
                if (v.pass && sibFails == 0) {
                    out.passed += 1;
                } else {
                    out.failed += 1;
                    if (printed < FAILURE_CAP) {
                        const char *detail = (v.pass) ? sibDetail : v.detail;
                        fprintf(stderr, "[%s] %s: %s\n  %s\n",
                                sourceName(tc->source), op_name(tc->canonicalOp), tc->text, detail);
                        printed += 1;
                    }
                }
            }
        }
        i += 1;
    }
    return out;
}

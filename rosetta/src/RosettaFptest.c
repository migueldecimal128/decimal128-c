// SPDX-License-Identifier: MIT
#include "RosettaFptest.h"

#include <string.h>

#include "RosettaCanonicalOp.h"
#include "RosettaRender.h"
#include "RosettaText.h"
#include "Round.h"
#include "Verify.h"

static void copyField(char *dst, size_t cap, const char *src) {
    size_t n = strlen(src);
    // A field longer than its buffer would be silently truncated: fail loudly.
    verify("corpus field longer than its buffer (raise RC_OPSTR)", n < cap);
    if (n >= cap) { n = cap - 1; }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

// fptest rounding token -> Round. (=0 ties-even, =^ ties-away, > toward+,
// < toward-, 0 toward-zero.) Mirrors FptestLine.roundingDirection().
static Round fptestRound(const char *tok) {
    if (strcmp(tok, "=0") == 0) { return ROUND_TIES_TO_EVEN; }
    if (strcmp(tok, "=^") == 0) { return ROUND_TIES_TO_AWAY; }
    if (strcmp(tok, ">") == 0) { return ROUND_TOWARD_POSITIVE; }
    if (strcmp(tok, "<") == 0) { return ROUND_TOWARD_NEGATIVE; }
    if (strcmp(tok, "0") == 0) { return ROUND_TOWARD_ZERO; }
    impossible("fptest: unknown rounding token");
}

// Stage-1 include map (RosettaFptestMaps): fptest carries only the four basic
// arithmetic operators, and all four are in scope. exclude is empty. Returns the
// CanonicalOp, or -1 for an operator not in the map.
int fp_includeOp(const char *op) {
    if (strcmp(op, "+") == 0) { return OP_d128_add_ctx; }
    if (strcmp(op, "-") == 0) { return OP_d128_subtract_ctx; }
    if (strcmp(op, "*") == 0) { return OP_d128_multiply_ctx; }
    if (strcmp(op, "/") == 0) { return OP_d128_divide_ctx; }
    return -1;
}

// The trap column (xuozi letters between rounding and operands): a non-empty
// token all of whose characters are exception letters. Operands always start
// with a sign/digit/Q/S, so they never collide.
static bool isTrappedException(const char *tok) {
    if (tok[0] == '\0') { return false; }
    return rt_allCharsIn(tok, "xuozi");
}

bool fp_parseLine(const char *line, RosettaCase *out) {
    char trimmed[RC_TEXT];
    rt_trim(line, trimmed, sizeof trimmed);
    if (trimmed[0] == '\0') { return false; }

    RtTokens tokens;
    rt_splitWhitespace(trimmed, &tokens);
    if (tokens.n < 1) { return false; }

    // Coarse width pre-filter on the format prefix: only d128 lines survive (d64
    // and any header/comment line are dropped categorically).
    if (!rt_hasPrefix(tokens.tok[0], "d128")) { return false; }
    const char *op = tokens.tok[0] + 4; // drop "d128"
    int canonical = fp_includeOp(op);
    if (canonical < 0) { return false; } // operator out of scope

    demand("fptest: line truncated before rounding/operands", tokens.n >= 3);
    const char *round = tokens.tok[1];

    int i = 2;
    const char *traps = "";
    if (isTrappedException(tokens.tok[i])) {
        traps = tokens.tok[i];
        i += 1;
    }

    int arrow = rt_indexOf(&tokens, "->");
    demand("fptest: missing '->'", arrow > i); // at least one operand before it

    memset(out, 0, sizeof *out);
    out->source = SRC_FPTEST;
    copyField(out->text, sizeof out->text, trimmed);
    out->canonicalOp = canonical;
    copyField(out->rounding, sizeof out->rounding, rr_roundName(fptestRound(round)));

    int numOps = 0;
    while (i < arrow) {
        demand("fptest: too many operands", numOps < RC_MAX_OPERANDS);
        copyField(out->operands[numOps], RC_OPSTR, tokens.tok[i]);
        numOps += 1;
        i += 1;
    }
    out->numOperands = numOps;

    demand("fptest: missing result after '->'", arrow + 1 < tokens.n);
    copyField(out->resultStr, sizeof out->resultStr, tokens.tok[arrow + 1]);

    const char *exceptions = (arrow + 2 < tokens.n) ? tokens.tok[arrow + 2] : "";
    rr_flagLetters(exceptions, out->expectedFlags, sizeof out->expectedFlags);

    out->hasTraps = (traps[0] != '\0');
    copyField(out->traps, sizeof out->traps, traps);
    return true;
}

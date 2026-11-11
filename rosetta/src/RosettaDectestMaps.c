// SPDX-License-Identifier: MIT
#include "RosettaDectestMaps.h"

#include <stddef.h>
#include <string.h>

#include "RosettaCanonicalOp.h"

// Generated from decimal128-swift RosettaDectestMaps.swift. See the header.

int dect_includeOp(const char *op) {
    if (strcmp(op, "abs") == 0) { return OP_d128_abs; }
    if (strcmp(op, "add") == 0) { return OP_d128_add_ctx; }
    if (strcmp(op, "apply") == 0) { return OP_d128_apply_ctx; }
    if (strcmp(op, "canonical") == 0) { return OP_d128_copy; }
    if (strcmp(op, "class") == 0) { return OP_d128_ieeeClass; }
    if (strcmp(op, "compare") == 0) { return OP_d128_compare_ctx; }
    if (strcmp(op, "comparesig") == 0) { return OP_d128_compareSignaling_ctx; }
    if (strcmp(op, "comparetotal") == 0) { return OP_d128_compareTotal; }
    if (strcmp(op, "comparetotmag") == 0) { return OP_d128_compareTotalMag; }
    if (strcmp(op, "copy") == 0) { return OP_d128_copy; }
    if (strcmp(op, "copyabs") == 0) { return OP_d128_abs; }
    if (strcmp(op, "copynegate") == 0) { return OP_d128_negate; }
    if (strcmp(op, "copysign") == 0) { return OP_d128_copySign; }
    if (strcmp(op, "divide") == 0) { return OP_d128_divide_ctx; }
    if (strcmp(op, "divideint") == 0) { return OP_d128_divideInteger_ctx; }
    if (strcmp(op, "exp") == 0) { return OP_d128_exp_ctx; }
    if (strcmp(op, "fma") == 0) { return OP_d128_fma_ctx; }
    if (strcmp(op, "ln") == 0) { return OP_d128_ln_ctx; }
    if (strcmp(op, "log10") == 0) { return OP_d128_log10_ctx; }
    if (strcmp(op, "logb") == 0) { return OP_d128_logB; }
    if (strcmp(op, "max") == 0) { return OP_d128_maximumNumber_ctx; }
    if (strcmp(op, "maxmag") == 0) { return OP_d128_maximumMagnitudeNumber_ctx; }
    if (strcmp(op, "min") == 0) { return OP_d128_minimumNumber_ctx; }
    if (strcmp(op, "minmag") == 0) { return OP_d128_minimumMagnitudeNumber_ctx; }
    if (strcmp(op, "minus") == 0) { return OP_d128_negate; }
    if (strcmp(op, "multiply") == 0) { return OP_d128_multiply_ctx; }
    if (strcmp(op, "nextminus") == 0) { return OP_d128_nextDown; }
    if (strcmp(op, "nextplus") == 0) { return OP_d128_nextUp; }
    if (strcmp(op, "quantize") == 0) { return OP_d128_quantize; }
    if (strcmp(op, "reduce") == 0) { return OP_d128_stripTrailingZeros; }
    if (strcmp(op, "remainder") == 0) { return OP_d128_remainderTrunc_ctx; }
    if (strcmp(op, "remaindernear") == 0) { return OP_d128_remainderNear_ctx; }
    if (strcmp(op, "samequantum") == 0) { return OP_d128_sameQuantum; }
    if (strcmp(op, "scaleb") == 0) { return OP_d128_scaleB; }
    if (strcmp(op, "subtract") == 0) { return OP_d128_subtract_ctx; }
    if (strcmp(op, "tointegralx") == 0) { return OP_d128_roundToIntegralSignalInexact; }
    if (strcmp(op, "toEng") == 0) { return OP_d128_toEngString; }
    if (strcmp(op, "toSci") == 0) { return OP_d128_toString; }
    if (strcmp(op, "tosci") == 0) { return OP_d128_toString; }
    return -1;
}

static const char *const kExclude[] = {
    "plus",
    "shift",
};

bool dect_isExcluded(const char *op) {
    size_t i = 0;
    size_t n = sizeof kExclude / sizeof kExclude[0];
    while (i < n) {
        if (strcmp(op, kExclude[i]) == 0) { return true; }
        i += 1;
    }
    return false;
}

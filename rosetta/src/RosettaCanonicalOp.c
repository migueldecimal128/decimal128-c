// SPDX-License-Identifier: MIT
#include "RosettaCanonicalOp.h"

#include <string.h>

#include "Verify.h"

// Name table generated from the CanonicalOp enum (mnemonic = identifier
// minus the OP_ prefix). op_name is the identity map; op_byName its inverse.
static const char *const OP_NAMES[OP_COUNT] = {
    "d128_add_ctx",
    "d128_subtract_ctx",
    "d128_multiply_ctx",
    "d128_divide_ctx",
    "d128_fma_ctx",
    "d128_sqrt_ctx",
    "d128_isFinite",
    "d128_isInf",
    "d128_isNaN",
    "d128_isQNaN",
    "d128_isNormal",
    "d128_isSignaling",
    "d128_isSigned",
    "d128_isSubnormal",
    "d128_isZero",
    "d128_isEqual_ctx",
    "d128_isNotEqual_ctx",
    "d128_isGreater_ctx",
    "d128_isGreaterEqual_ctx",
    "d128_isGreaterUnordered_ctx",
    "d128_isLess_ctx",
    "d128_isLessEqual_ctx",
    "d128_isLessUnordered_ctx",
    "d128_isNotGreater_ctx",
    "d128_isNotLess_ctx",
    "d128_isOrdered_ctx",
    "d128_isUnordered_ctx",
    "d128_isGreaterSignaling_ctx",
    "d128_isGreaterEqualSignaling_ctx",
    "d128_isGreaterUnorderedSignaling_ctx",
    "d128_isLessSignaling_ctx",
    "d128_isLessEqualSignaling_ctx",
    "d128_isLessUnorderedSignaling_ctx",
    "d128_isNotGreaterSignaling_ctx",
    "d128_isNotLessSignaling_ctx",
    "d128_totalOrder",
    "d128_totalOrderMag",
    "d128_compare_ctx",
    "d128_compareSignaling_ctx",
    "d128_compareTotal",
    "d128_compareTotalMag",
    "d128_abs",
    "d128_copy",
    "d128_negate",
    "d128_stripTrailingZeros",
    "d128_apply_ctx",
    "d128_copySign",
    "d128_exp_ctx",
    "d128_exp10_ctx",
    "d128_ln_ctx",
    "d128_log10_ctx",
    "d128_logB_ctxnull",
    "d128_nextUp_ctxnull",
    "d128_nextDown_ctxnull",
    "d128_roundToIntegralSignalInexact",
    "d128_round_integral_nearest_even",
    "d128_round_integral_nearest_away",
    "d128_round_integral_zero",
    "d128_round_integral_positive",
    "d128_round_integral_negative",
    "d128_quantize_ctxnull",
    "d128_remainderNear_ctx",
    "d128_remainderTrunc_ctx",
    "d128_divideInteger_ctx",
    "d128_scaleB_ctxnull",
    "d128_pown_ctx",
    "d128_pow_ctx",
    "d128_rootn_ctx",
    "d128_compound_ctx",
    "d128_maximumNumber_ctx",
    "d128_minimumNumber_ctx",
    "d128_maximumMagnitudeNumber_ctx",
    "d128_minimumMagnitudeNumber_ctx",
    "d128_minimum_ctx",
    "d128_maximum_ctx",
    "d128_minimumMagnitude_ctx",
    "d128_maximumMagnitude_ctx",
    "d128_to_int64_rnint",
    "d128_to_int64_rninta",
    "d128_to_int64_ceil",
    "d128_to_int64_floor",
    "d128_to_int64_int",
    "d128_to_int64_xrnint",
    "d128_to_int64_xrninta",
    "d128_to_int64_xceil",
    "d128_to_int64_xfloor",
    "d128_to_int64_xint",
    "d128_quantexp",
    "d128_ieeeClass",
    "d128_toString",
    "d128_toEngString",
    "d128_toExpString",
    "d128_toRawString",
    "d128_sameQuantum",
    "d128_to_uint64_int",
    "d128_fitsInt64",
    "d128_fitsUInt64",
    "d128_square_ctx",
    "d128_from_bid64",
    "d128_from_dpd64",
    "d128_parse",
};

const char *op_name(int op) {
    verify("", op >= 0 && op < OP_COUNT);
    return OP_NAMES[op];
}

int op_byName(const char *s) {
    int i = 0;
    while (i < OP_COUNT) {
        if (strcmp(OP_NAMES[i], s) == 0) { return i; }
        i += 1;
    }
    return -1;
}

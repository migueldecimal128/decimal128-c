// SPDX-License-Identifier: MIT
#include "RosettaIntelMaps.h"

#include <stddef.h>
#include <string.h>

#include "RosettaCanonicalOp.h"

// Generated from decimal128-swift RosettaIntelMaps.swift. See the header.

bool intel_inScope(const char *op) { return strncmp(op, "bid128_", 7) == 0; }

int intel_includeOp(const char *op) {
    if (strcmp(op, "bid128_abs") == 0) { return OP_d128_abs; }
    if (strcmp(op, "bid128_add") == 0) { return OP_d128_add_ctx; }
    if (strcmp(op, "bid128_class") == 0) { return OP_d128_ieeeClass; }
    if (strcmp(op, "bid128_copy") == 0) { return OP_d128_copy; }
    if (strcmp(op, "bid128_copySign") == 0) { return OP_d128_copySign; }
    if (strcmp(op, "bid128_div") == 0) { return OP_d128_divide_ctx; }
    if (strcmp(op, "bid128_exp") == 0) { return OP_d128_exp_ctx; }
    if (strcmp(op, "bid128_exp10") == 0) { return OP_d128_exp10_ctx; }
    if (strcmp(op, "bid128_expm1") == 0) { return OP_d128_expm1_ctx; }
    if (strcmp(op, "bid128_fma") == 0) { return OP_d128_fma_ctx; }
    if (strcmp(op, "bid128_fmod") == 0) { return OP_d128_remainderTrunc_ctx; }
    if (strcmp(op, "bid128_from_int32") == 0) { return OP_d128_fromInt64; }
    if (strcmp(op, "bid128_from_int64") == 0) { return OP_d128_fromInt64; }
    if (strcmp(op, "bid128_from_string") == 0) { return OP_d128_parse_ctx; }
    if (strcmp(op, "bid128_from_uint32") == 0) { return OP_d128_fromUInt64; }
    if (strcmp(op, "bid128_from_uint64") == 0) { return OP_d128_fromUInt64; }
    if (strcmp(op, "bid128_isFinite") == 0) { return OP_d128_isFinite; }
    if (strcmp(op, "bid128_isInf") == 0) { return OP_d128_isInf; }
    if (strcmp(op, "bid128_isNaN") == 0) { return OP_d128_isNaN; }
    if (strcmp(op, "bid128_isNormal") == 0) { return OP_d128_isNormal; }
    if (strcmp(op, "bid128_isSignaling") == 0) { return OP_d128_isSignaling; }
    if (strcmp(op, "bid128_isSigned") == 0) { return OP_d128_isSigned; }
    if (strcmp(op, "bid128_isSubnormal") == 0) { return OP_d128_isSubnormal; }
    if (strcmp(op, "bid128_isZero") == 0) { return OP_d128_isZero; }
    if (strcmp(op, "bid128_ldexp") == 0) { return OP_d128_scaleB; }
    if (strcmp(op, "bid128_llquantexp") == 0) { return OP_d128_quantexp; }
    if (strcmp(op, "bid128_llrint") == 0) { return OP_d128_toInt64SignalInexact_ctx; }
    if (strcmp(op, "bid128_llround") == 0) { return OP_d128_to_int64_rninta; }
    if (strcmp(op, "bid128_log") == 0) { return OP_d128_ln_ctx; }
    if (strcmp(op, "bid128_log10") == 0) { return OP_d128_log10_ctx; }
    if (strcmp(op, "bid128_log1p") == 0) { return OP_d128_lnp1_ctx; }
    if (strcmp(op, "bid128_logb") == 0) { return OP_d128_logB; }
    if (strcmp(op, "bid128_lrint") == 0) { return OP_d128_toInt64SignalInexact_ctx; }
    if (strcmp(op, "bid128_lround") == 0) { return OP_d128_to_int64_rninta; }
    if (strcmp(op, "bid128_maxnum") == 0) { return OP_d128_maximumNumber_ctx; }
    if (strcmp(op, "bid128_maxnum_mag") == 0) { return OP_d128_maximumMagnitudeNumber_ctx; }
    if (strcmp(op, "bid128_minnum") == 0) { return OP_d128_minimumNumber_ctx; }
    if (strcmp(op, "bid128_minnum_mag") == 0) { return OP_d128_minimumMagnitudeNumber_ctx; }
    if (strcmp(op, "bid128_mul") == 0) { return OP_d128_multiply_ctx; }
    if (strcmp(op, "bid128_nearbyint") == 0) { return OP_d128_roundToIntegral_ctx; }
    if (strcmp(op, "bid128_negate") == 0) { return OP_d128_negate; }
    if (strcmp(op, "bid128_nextdown") == 0) { return OP_d128_nextDown; }
    if (strcmp(op, "bid128_nextup") == 0) { return OP_d128_nextUp; }
    if (strcmp(op, "bid128_quantexp") == 0) { return OP_d128_quantexp; }
    if (strcmp(op, "bid128_quantize") == 0) { return OP_d128_quantize; }
    if (strcmp(op, "bid128_quiet_equal") == 0) { return OP_d128_isEqual_ctx; }
    if (strcmp(op, "bid128_quiet_greater") == 0) { return OP_d128_isGreater_ctx; }
    if (strcmp(op, "bid128_quiet_greater_equal") == 0) { return OP_d128_isGreaterEqual_ctx; }
    if (strcmp(op, "bid128_quiet_greater_unordered") == 0) { return OP_d128_isGreaterUnordered_ctx; }
    if (strcmp(op, "bid128_quiet_less") == 0) { return OP_d128_isLess_ctx; }
    if (strcmp(op, "bid128_quiet_less_equal") == 0) { return OP_d128_isLessEqual_ctx; }
    if (strcmp(op, "bid128_quiet_less_unordered") == 0) { return OP_d128_isLessUnordered_ctx; }
    if (strcmp(op, "bid128_quiet_not_equal") == 0) { return OP_d128_isNotEqual_ctx; }
    if (strcmp(op, "bid128_quiet_not_greater") == 0) { return OP_d128_isNotGreater_ctx; }
    if (strcmp(op, "bid128_quiet_not_less") == 0) { return OP_d128_isNotLess_ctx; }
    if (strcmp(op, "bid128_quiet_ordered") == 0) { return OP_d128_isOrdered_ctx; }
    if (strcmp(op, "bid128_quiet_unordered") == 0) { return OP_d128_isUnordered_ctx; }
    if (strcmp(op, "bid128_rem") == 0) { return OP_d128_remainderNear_ctx; }
    if (strcmp(op, "bid128_round_integral_exact") == 0) { return OP_d128_roundToIntegralSignalInexact; }
    if (strcmp(op, "bid128_round_integral_nearest_away") == 0) { return OP_d128_round_integral_nearest_away; }
    if (strcmp(op, "bid128_round_integral_nearest_even") == 0) { return OP_d128_round_integral_nearest_even; }
    if (strcmp(op, "bid128_round_integral_negative") == 0) { return OP_d128_round_integral_negative; }
    if (strcmp(op, "bid128_round_integral_positive") == 0) { return OP_d128_round_integral_positive; }
    if (strcmp(op, "bid128_round_integral_zero") == 0) { return OP_d128_round_integral_zero; }
    if (strcmp(op, "bid128_sameQuantum") == 0) { return OP_d128_sameQuantum; }
    if (strcmp(op, "bid128_scalbln") == 0) { return OP_d128_scaleB; }
    if (strcmp(op, "bid128_scalbn") == 0) { return OP_d128_scaleB; }
    if (strcmp(op, "bid128_signaling_greater") == 0) { return OP_d128_isGreaterSignaling_ctx; }
    if (strcmp(op, "bid128_signaling_greater_equal") == 0) { return OP_d128_isGreaterEqualSignaling_ctx; }
    if (strcmp(op, "bid128_signaling_greater_unordered") == 0) { return OP_d128_isGreaterUnorderedSignaling_ctx; }
    if (strcmp(op, "bid128_signaling_less") == 0) { return OP_d128_isLessSignaling_ctx; }
    if (strcmp(op, "bid128_signaling_less_equal") == 0) { return OP_d128_isLessEqualSignaling_ctx; }
    if (strcmp(op, "bid128_signaling_less_unordered") == 0) { return OP_d128_isLessUnorderedSignaling_ctx; }
    if (strcmp(op, "bid128_signaling_not_greater") == 0) { return OP_d128_isNotGreaterSignaling_ctx; }
    if (strcmp(op, "bid128_signaling_not_less") == 0) { return OP_d128_isNotLessSignaling_ctx; }
    if (strcmp(op, "bid128_sqrt") == 0) { return OP_d128_sqrt_ctx; }
    if (strcmp(op, "bid128_sub") == 0) { return OP_d128_subtract_ctx; }
    if (strcmp(op, "bid128_to_int64_ceil") == 0) { return OP_d128_to_int64_ceil; }
    if (strcmp(op, "bid128_to_int64_floor") == 0) { return OP_d128_to_int64_floor; }
    if (strcmp(op, "bid128_to_int64_int") == 0) { return OP_d128_to_int64_int; }
    if (strcmp(op, "bid128_to_int64_rnint") == 0) { return OP_d128_to_int64_rnint; }
    if (strcmp(op, "bid128_to_int64_rninta") == 0) { return OP_d128_to_int64_rninta; }
    if (strcmp(op, "bid128_to_int64_xceil") == 0) { return OP_d128_to_int64_xceil; }
    if (strcmp(op, "bid128_to_int64_xfloor") == 0) { return OP_d128_to_int64_xfloor; }
    if (strcmp(op, "bid128_to_int64_xint") == 0) { return OP_d128_to_int64_xint; }
    if (strcmp(op, "bid128_to_int64_xrnint") == 0) { return OP_d128_to_int64_xrnint; }
    if (strcmp(op, "bid128_to_int64_xrninta") == 0) { return OP_d128_to_int64_xrninta; }
    // Unsigned convert-to-integer: the full directed family, mirroring the
    // signed side (core d128_toUInt64{TiesToEven,TiesToAway,TowardZero,
    // TowardPositive,TowardNegative}[SignalInexact]).
    if (strcmp(op, "bid128_to_uint64_ceil") == 0) { return OP_d128_to_uint64_ceil; }
    if (strcmp(op, "bid128_to_uint64_floor") == 0) { return OP_d128_to_uint64_floor; }
    if (strcmp(op, "bid128_to_uint64_int") == 0) { return OP_d128_to_uint64_int; }
    if (strcmp(op, "bid128_to_uint64_rnint") == 0) { return OP_d128_to_uint64_rnint; }
    if (strcmp(op, "bid128_to_uint64_rninta") == 0) { return OP_d128_to_uint64_rninta; }
    if (strcmp(op, "bid128_to_uint64_xceil") == 0) { return OP_d128_to_uint64_xceil; }
    if (strcmp(op, "bid128_to_uint64_xfloor") == 0) { return OP_d128_to_uint64_xfloor; }
    if (strcmp(op, "bid128_to_uint64_xint") == 0) { return OP_d128_to_uint64_xint; }
    if (strcmp(op, "bid128_to_uint64_xrnint") == 0) { return OP_d128_to_uint64_xrnint; }
    if (strcmp(op, "bid128_to_uint64_xrninta") == 0) { return OP_d128_to_uint64_xrninta; }
    if (strcmp(op, "bid128_totalOrder") == 0) { return OP_d128_totalOrder; }
    if (strcmp(op, "bid128_totalOrderMag") == 0) { return OP_d128_totalOrderMag; }
    return -1;
}

// The exclude blacklist (key set only; the documented reasons live in the Swift
// source). Used by the §6 operator-coverage meta-test.
static const char *const kExclude[] = {
    "bid128_acos",
    "bid128_acosh",
    "bid128_asin",
    "bid128_asinh",
    "bid128_atan",
    "bid128_atan2",
    "bid128_atanh",
    "bid128_cbrt",
    "bid128_cos",
    "bid128_cosh",
    "bid128_erf",
    "bid128_erfc",
    "bid128_exp2",
    "bid128_fdim",
    "bid128_frexp",
    "bid128_hypot",
    "bid128_ilogb",
    "bid128_inf",
    "bid128_isCanonical",
    "bid128_lgamma",
    "bid128_log2",
    "bid128_modf",
    "bid128_nan",
    "bid128_nextafter",
    "bid128_nexttoward",
    "bid128_pow",
    "bid128_quantum",
    "bid128_radix",
    "bid128_sin",
    "bid128_sinh",
    "bid128_tan",
    "bid128_tanh",
    "bid128_tgamma",
    "bid128_to_bid32",
    "bid128_to_bid64",
    "bid128_to_binary128",
    "bid128_to_binary32",
    "bid128_to_binary64",
    "bid128_to_binary80",
    "bid128_to_int16_ceil",
    "bid128_to_int16_floor",
    "bid128_to_int16_int",
    "bid128_to_int16_rnint",
    "bid128_to_int16_rninta",
    "bid128_to_int16_xceil",
    "bid128_to_int16_xfloor",
    "bid128_to_int16_xint",
    "bid128_to_int16_xrnint",
    "bid128_to_int16_xrninta",
    "bid128_to_int32_ceil",
    "bid128_to_int32_floor",
    "bid128_to_int32_int",
    "bid128_to_int32_rnint",
    "bid128_to_int32_rninta",
    "bid128_to_int32_xceil",
    "bid128_to_int32_xfloor",
    "bid128_to_int32_xint",
    "bid128_to_int32_xrnint",
    "bid128_to_int32_xrninta",
    "bid128_to_int8_ceil",
    "bid128_to_int8_floor",
    "bid128_to_int8_int",
    "bid128_to_int8_rnint",
    "bid128_to_int8_rninta",
    "bid128_to_int8_xceil",
    "bid128_to_int8_xfloor",
    "bid128_to_int8_xint",
    "bid128_to_int8_xrnint",
    "bid128_to_int8_xrninta",
    "bid128_to_string",
    "bid128_to_uint16_ceil",
    "bid128_to_uint16_floor",
    "bid128_to_uint16_int",
    "bid128_to_uint16_rnint",
    "bid128_to_uint16_rninta",
    "bid128_to_uint16_xceil",
    "bid128_to_uint16_xfloor",
    "bid128_to_uint16_xint",
    "bid128_to_uint16_xrnint",
    "bid128_to_uint16_xrninta",
    "bid128_to_uint32_ceil",
    "bid128_to_uint32_floor",
    "bid128_to_uint32_int",
    "bid128_to_uint32_rnint",
    "bid128_to_uint32_rninta",
    "bid128_to_uint32_xceil",
    "bid128_to_uint32_xfloor",
    "bid128_to_uint32_xint",
    "bid128_to_uint32_xrnint",
    "bid128_to_uint32_xrninta",
    // bid128_to_uint64_* (all directions + x-forms) are now wired to the
    // directed unsigned core family (see include map above) -> not excluded.
    "bid128_to_uint8_ceil",
    "bid128_to_uint8_floor",
    "bid128_to_uint8_int",
    "bid128_to_uint8_rnint",
    "bid128_to_uint8_rninta",
    "bid128_to_uint8_xceil",
    "bid128_to_uint8_xfloor",
    "bid128_to_uint8_xint",
    "bid128_to_uint8_xrnint",
    "bid128_to_uint8_xrninta",
};

bool intel_isExcluded(const char *op) {
    size_t i = 0;
    size_t n = sizeof kExclude / sizeof kExclude[0];
    while (i < n) {
        if (strcmp(op, kExclude[i]) == 0) { return true; }
        i += 1;
    }
    return false;
}

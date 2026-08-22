// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "D128.h"
#include "D128CodecBid.h"
#include "D128CodecDpd.h"

// Phase B codec self-checks (no corpus oracle yet -- that arrives in R0):
//   * exhaustive declet codec round trip (the highest transcription risk),
//   * BID and DPD encode->decode round trips on a spread of canonical values,
//   * BID and DPD are wholly different code paths, so a value that round trips
//     through both is strong evidence both directions are correct.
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

static U128 u128(int64_t lo, int64_t hi) {
    U128 v = {.dw0 = lo, .dw1 = hi};
    return v;
}

static void roundTrip(D128 x, const char *label) {
    D128 viaBid = d128_from_bid128(d128_to_bid128(x));
    CHECK(d128_bitwiseEQ(viaBid, x), "BID round trip [%s]: %llx:%llx -> %llx:%llx",
          label, (unsigned long long)x.ubdHi64, (unsigned long long)x.ubdLo64,
          (unsigned long long)viaBid.ubdHi64, (unsigned long long)viaBid.ubdLo64);
    D128 viaDpd = d128_from_dpd128(d128_to_dpd128(x));
    CHECK(d128_bitwiseEQ(viaDpd, x), "DPD round trip [%s]: %llx:%llx -> %llx:%llx",
          label, (unsigned long long)x.ubdHi64, (unsigned long long)x.ubdLo64,
          (unsigned long long)viaDpd.ubdHi64, (unsigned long long)viaDpd.ubdLo64);
}

// Decode a 64-bit BID (decimal64) pattern and check it equals the expected D128.
// The bits are passed as uint64_t (raw pattern) and reinterpreted to the int64_t
// scalar d128_from_bid64 accepts.
static void checkBid64(uint64_t bits, D128 expected, const char *label) {
    D128 decoded = d128_from_bid64((int64_t)bits);
    CHECK(d128_bitwiseEQ(decoded, expected),
          "bid64 decode [%s]: got %llx:%llx want %llx:%llx", label,
          (unsigned long long)decoded.ubdHi64, (unsigned long long)decoded.ubdLo64,
          (unsigned long long)expected.ubdHi64, (unsigned long long)expected.ubdLo64);
}

// Decode a 64-bit DPD (decimal64) pattern and check it equals the expected D128.
static void checkDpd64(uint64_t bits, D128 expected, const char *label) {
    D128 decoded = d128_from_dpd64((int64_t)bits);
    CHECK(d128_bitwiseEQ(decoded, expected),
          "dpd64 decode [%s]: got %llx:%llx want %llx:%llx", label,
          (unsigned long long)decoded.ubdHi64, (unsigned long long)decoded.ubdLo64,
          (unsigned long long)expected.ubdHi64, (unsigned long long)expected.ubdLo64);
}

int main(void) {
    // --- Declet codec: exhaustive 0..999 round trip. ---
    for (int64_t n = 0; n <= 999; n++) {
        int64_t declet = dpdEncodeDeclet(n);
        CHECK(declet >= 0 && declet <= 1023, "encode declet in range for %lld", (long long)n);
        int64_t back = dpdDecodeDeclet(declet);
        CHECK(back == n, "declet round trip %lld -> %lld -> %lld",
              (long long)n, (long long)declet, (long long)back);
    }
    // Every 10-bit pattern (incl. non-canonical) decodes to a valid 0..999.
    for (int64_t declet = 0; declet <= 1023; declet++) {
        int64_t v = dpdDecodeDeclet(declet);
        CHECK(v >= 0 && v <= 999, "decode declet %lld in 0..999 (got %lld)",
              (long long)declet, (long long)v);
    }

    // --- Integer values. ---
    roundTrip(d128_fromInt64(0), "0");
    roundTrip(d128_fromInt64(1), "1");
    roundTrip(d128_fromInt64(-1), "-1");
    roundTrip(d128_fromInt64(9), "9");
    roundTrip(d128_fromInt64(123456789), "123456789");
    roundTrip(d128_fromInt64(-987654321987654321LL), "-987654321987654321");

    // --- Finite with explicit exponents and coefficients. ---
    roundTrip(d128_fromSignQExpCoeff(false, -3, u128(123456789, 0)), "1.23456789");
    roundTrip(d128_fromSignQExpCoeff(true, 6111, pow10U128(33)), "neg 10^33 e6111");
    roundTrip(d128_fromSignQExpCoeff(false, -6176, u128(1, 0)), "tiny 1e-6176");
    roundTrip(d128_fromSignQExpCoeff(false, 0, pow10U128(20)), "10^20");
    // > 18 digits with both binHi and binLo populated (exercises the declet
    // split with a non-zero low chunk).
    roundTrip(d128_fromSignQExpCoeff(true, -10, u128(0x1234567890ABCDEFLL, 0x12)), "wide coeff");
    roundTrip(d128_fromSignQExpCoeff(false, 100, pow10U128(33)), "10^33 e100 (peels MSD)");

    // --- Zeros (cohort exponent must survive). ---
    roundTrip(d128_zero(false, 0), "+0");
    roundTrip(d128_zero(true, -100), "-0 e-100");
    roundTrip(d128_zero(false, 6111), "+0 e6111");

    // --- Non-finites. ---
    roundTrip(D128_POS_INFINITY, "+inf");
    roundTrip(D128_NEG_INFINITY, "-inf");
    roundTrip(D128_QNAN0, "qNaN0");
    roundTrip(D128_SNAN0, "sNaN0");
    roundTrip(d128_nan_64x64(true, false, 0xABCDEF, 0x1234), "qNaN payload");
    roundTrip(d128_nan_64x64(false, true, 0x1, 0x0), "sNaN payload 1");

    // --- BID and DPD must decode their own encodings of the same value to the
    //     same canonical D128 (already implied by round trips, asserted here on
    //     a couple of cross-format pairs for clarity). ---
    {
        D128 x = d128_fromSignQExpCoeff(false, 5, u128(0x75BCD15, 0));
        CHECK(d128_bitwiseEQ(d128_from_bid128(d128_to_bid128(x)), d128_from_dpd128(d128_to_dpd128(x))),
              "BID and DPD agree on canonical decode");
    }

    // --- Decimal64 (BID) decode. decimal64 is a strict subset of decimal128, so
    //     d128_from_bid64 must produce the same canonical D128 as the Core factory.
    //     Decode-only (there is no bid64 encoder). ---
    checkBid64(0x31C0000000000001ULL, decimalFNZ_64x64(false, 0, 1, 0), "one");
    checkBid64(0xB1C0000000000001ULL, decimalFNZ_64x64(true, 0, 1, 0), "negOne");
    checkBid64(0x31C0000000000064ULL, decimalFNZ_64x64(false, 0, 100, 0), "hundred_q0");
    checkBid64(0x3180000000000064ULL, decimalFNZ_64x64(false, -2, 100, 0), "oneDotZeroZero");
    checkBid64(0x31C0000000000007ULL, decimalFNZ_64x64(false, 0, 7, 0), "seven");
    // Case B (leading digit 8): combination 6940 -> prefix 8, coeff = 8*2^50 + 5.
    checkBid64((6940ULL << 50) | 5ULL,
               decimalFNZ_64x64(false, 0, (int64_t)((8ULL << 50) | 5ULL), 0), "caseB_prefix8");
    // Non-canonical finite (prefix 9, coeff > 10^16 - 1) canonicalizes to zero.
    checkBid64(6941ULL << 50, d128_zero(false, 0), "caseB_prefix9_noncanonical");
    checkBid64(0x31C0000000000000ULL, d128_zero(false, 0), "posZero_q0");
    checkBid64(0x7800000000000000ULL, d128_infinity(false), "posInfinity");
    checkBid64(0xF800000000000000ULL, d128_infinity(true), "negInfinity");
    checkBid64(0x7C00000000000000ULL, d128_nan_64x64(false, false, 0, 0), "posQNaN");
    checkBid64(0x7E00000000000000ULL, d128_nan_64x64(false, true, 0, 0), "posSNaN");
    checkBid64(0xFC00000000000000ULL, d128_nan_64x64(true, false, 0, 0), "negQNaN");
    checkBid64(0x7C00000000003039ULL, d128_nan_64x64(false, false, 12345, 0), "qnan_payload_12345");
    checkBid64(0x7E00000000003039ULL, d128_nan_64x64(false, true, 12345, 0), "snan_payload_12345");
    // 15-digit max canonical payload (10^15 - 1); non-canonical (10^15) -> zero.
    checkBid64(0x7C00000000000000ULL | 999999999999999ULL,
               d128_nan_64x64(false, false, 999999999999999LL, 0), "qnan_payload_max15");
    checkBid64(0x7C00000000000000ULL | 1000000000000000ULL,
               d128_nan_64x64(false, false, 0, 0), "qnan_payload_noncanonical");

    // --- Decimal64 (DPD) decode. Mirrors the bid64 decode above: decimal64 is a
    //     strict subset of decimal128, so d128_from_dpd64 must produce the same
    //     canonical D128 as the Core factory. Decode-only (there is no dpd64
    //     encoder), reusing the shared declet decoder that dpd128Decode calls. ---
    checkDpd64(0x2238000000000001ULL, decimalFNZ_64x64(false, 0, 1, 0), "one");
    checkDpd64(0xA238000000000001ULL, decimalFNZ_64x64(true, 0, 1, 0), "negOne");
    checkDpd64(0x2238000000000007ULL, decimalFNZ_64x64(false, 0, 7, 0), "seven");
    checkDpd64(0x2238000000000400ULL, decimalFNZ_64x64(false, 0, 1000, 0), "thousand");
    checkDpd64(0x2230000000000080ULL, decimalFNZ_64x64(false, -2, 100, 0), "oneDotZeroZero");
    // Leading digit d0 folded in at 10^15 (Case A, prefix digit 1).
    checkDpd64(0x2638000000000000ULL,
               decimalFNZ_64x64(false, 0, INT64_C(1000000000000000), 0), "tenToThe15_leadingDigit");
    // Case B (leading digit 8 or 9): d0 = 9 -> 9 * 10^15.
    checkDpd64(0x6E38000000000000ULL,
               decimalFNZ_64x64(false, 0, INT64_C(9000000000000000), 0), "caseB_nineLeading");
    checkDpd64(0x2238000000000000ULL, d128_zero(false, 0), "posZero_q0");
    checkDpd64(0xA238000000000000ULL, d128_zero(true, 0), "negZero_q0");
    checkDpd64(0x7800000000000000ULL, d128_infinity(false), "posInfinity");
    checkDpd64(0xF800000000000000ULL, d128_infinity(true), "negInfinity");
    checkDpd64(0x7C00000000000000ULL, d128_nan_64x64(false, false, 0, 0), "posQNaN");
    checkDpd64(0x7E00000000000000ULL, d128_nan_64x64(false, true, 0, 0), "posSNaN");
    checkDpd64(0xFC00000000000000ULL, d128_nan_64x64(true, false, 0, 0), "negQNaN");
    checkDpd64(0x7C00000000000005ULL, d128_nan_64x64(false, false, 5, 0), "qnan_payload_5");
    checkDpd64(0x7C00000000000400ULL, d128_nan_64x64(false, false, 1000, 0), "qnan_payload_1000");
    checkDpd64(0x7E00000000000005ULL, d128_nan_64x64(false, true, 5, 0), "snan_payload_5");

    if (failures == 0) {
        printf("codec: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "codec: %d failure(s)\n", failures);
    return 1;
}

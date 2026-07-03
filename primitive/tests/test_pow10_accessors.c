// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "PrimitiveTables.h"
#include "U128Arith.h" // fromLoHi/add/sub_128_128x128

static int failures = 0;

int main(void) {
    mpz_t E, G;
    mpz_inits(E, G, NULL);

    // Region A: pow10_128_dw0/dw1(p) are the lo/hi dwords of POW10[p] (one u128
    // per value) and reconstruct 10^p.
    for (int p = 0; p <= 38; p++) {
#if DECIMAL128_NATIVE_UINT128
        CHECK(pow10_128_dw0(p) == (int64_t)POW10[p], "pow10_128_dw0(%d)", p);
        CHECK(pow10_128_dw1(p) == (int64_t)(POW10[p] >> 64), "pow10_128_dw1(%d)", p);
#else
        CHECK(pow10_128_dw0(p) == POW10[p << 1], "pow10_128_dw0(%d)", p);
        CHECK(pow10_128_dw1(p) == POW10[(p << 1) | 1], "pow10_128_dw1(%d)", p);
#endif
        mpz_ui_pow_ui(E, 10, (unsigned long)p);
        mpz_set_u128v(G, pow10_128_dw0(p), pow10_128_dw1(p));
        CHECK(mpz_cmp(E, G) == 0, "pow10 value %d", p);
    }

    // Region B: pow10_256_dw0..3(i) are the dwords of the (lo128, hi128) pair at
    // POW10_QUAD_BASE + (i<<1), reconstructing 10^(39+i).
    for (int i = 0; i <= 38; i++) {
        int b = POW10_QUAD_BASE + (i << 1);
#if DECIMAL128_NATIVE_UINT128
        CHECK(pow10_256_dw0(i) == (int64_t)POW10[b], "pow10_256_dw0(%d)", i);
        CHECK(pow10_256_dw1(i) == (int64_t)(POW10[b] >> 64), "pow10_256_dw1(%d)", i);
        CHECK(pow10_256_dw2(i) == (int64_t)POW10[b + 1], "pow10_256_dw2(%d)", i);
        CHECK(pow10_256_dw3(i) == (int64_t)(POW10[b + 1] >> 64), "pow10_256_dw3(%d)", i);
#else
        CHECK(pow10_256_dw0(i) == POW10[b << 1], "pow10_256_dw0(%d)", i);
        CHECK(pow10_256_dw1(i) == POW10[(b << 1) | 1], "pow10_256_dw1(%d)", i);
        CHECK(pow10_256_dw2(i) == POW10[(b + 1) << 1], "pow10_256_dw2(%d)", i);
        CHECK(pow10_256_dw3(i) == POW10[((b + 1) << 1) | 1], "pow10_256_dw3(%d)", i);
#endif
        mpz_ui_pow_ui(E, 10, (unsigned long)(39 + i));
        mpz_set_u256v(G, pow10_256_dw0(i), pow10_256_dw1(i), pow10_256_dw2(i), pow10_256_dw3(i));
        CHECK(mpz_cmp(E, G) == 0, "pow10_256 value %d", 39 + i);
    }

    // isLt/isGe_pow10_34 boundary: 10^34 - 1 (LT), 10^34 (GE), 10^34 + 1 (GE).
    int64_t b34lo = pow10_128_dw0(34), b34hi = pow10_128_dw1(34);
    U128 atBound = fromLoHi_128_64x64(b34lo, b34hi);
    U128 below = sub_128_128x128(atBound.dw0, atBound.dw1, 1, 0);
    U128 above = add_128_128x128(atBound.dw0, atBound.dw1, 1, 0);

    CHECK(isLt_pow10_34_bool_128(0, 0), "isLt(0)");
    CHECK(!isGe_pow10_34_bool_128(0, 0), "isGe(0)");
    CHECK(isLt_pow10_34_bool_128(below.dw0, below.dw1), "isLt(10^34-1)");
    CHECK(!isGe_pow10_34_bool_128(below.dw0, below.dw1), "isGe(10^34-1)");
    CHECK(!isLt_pow10_34_bool_128(atBound.dw0, atBound.dw1), "isLt(10^34)");
    CHECK(isGe_pow10_34_bool_128(atBound.dw0, atBound.dw1), "isGe(10^34)");
    CHECK(!isLt_pow10_34_bool_128(above.dw0, above.dw1), "isLt(10^34+1)");
    CHECK(isGe_pow10_34_bool_128(above.dw0, above.dw1), "isGe(10^34+1)");

    mpz_clears(E, G, NULL);
    if (failures == 0) {
        printf("pow10_accessors: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "pow10_accessors: %d failure(s)\n", failures);
    return 1;
}

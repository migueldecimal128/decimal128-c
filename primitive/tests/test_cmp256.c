// SPDX-License-Identifier: MIT
#include "test_util.h"
#include "U256.h"

static int failures = 0;

static int sgn(int v) { return (v < 0) ? -1 : (v > 0) ? 1 : 0; }

int main(void) {
    // Crafted values spanning both 128-bit halves, including pairs that differ
    // only in the low half, only in the high half, and only by one ulp.
    static const int64_t V[][4] = {
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {-1, 0, 0, 0},                         // lo half = 2^64-1
        {0, 1, 0, 0},                          // bit 64
        {-1, -1, 0, 0},                        // lo half all ones (2^128-1)
        {0, 0, 1, 0},                          // bit 128
        {1, 0, 1, 0},                          // hi equal, lo differs
        {0, 0, -1, -1},                        // hi half all ones
        {0x123456789ABCDEF0, 0x0FEDCBA987654321, 0x1111222233334444, 0x5555666677778888},
        {0x123456789ABCDEF0, 0x0FEDCBA987654321, 0x1111222233334444, 0x5555666677778889}, // +1 in dw3
        {-1, -1, -1, -1},                      // 2^256-1 (max)
    };
    int n = (int)(sizeof(V) / sizeof(V[0]));

    mpz_t a, b;
    mpz_inits(a, b, NULL);

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            mpz_set_u256v(a, V[i][0], V[i][1], V[i][2], V[i][3]);
            mpz_set_u256v(b, V[j][0], V[j][1], V[j][2], V[j][3]);
            int expected = sgn(mpz_cmp(a, b));
            int got = sgn(cmp_int_256x256(V[i][0], V[i][1], V[i][2], V[i][3],
                                          V[j][0], V[j][1], V[j][2], V[j][3]));
            CHECK(got == expected, "cmp256 [%d]x[%d]: got %d want %d", i, j, got, expected);
        }
    }

    mpz_clears(a, b, NULL);
    if (failures == 0) {
        printf("cmp256: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "cmp256: %d failure(s)\n", failures);
    return 1;
}

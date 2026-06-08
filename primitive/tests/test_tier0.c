// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>

#include <gmp.h>

#include "tier0.h"

// Minimal test harness: count failures, report each, nonzero exit on failure
// (CTest keys on the exit code).
static int failures = 0;
#define CHECK(cond, ...)                                       \
    do {                                                       \
        if (!(cond)) {                                         \
            failures++;                                        \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
            fprintf(stderr, __VA_ARGS__);                      \
            fprintf(stderr, "\n");                             \
        }                                                      \
    } while (0)

// GMP oracle: high 64 bits of the unsigned 64x64 product.
static uint64_t umulhi_gmp(uint64_t a, uint64_t b) {
    mpz_t A, B, P;
    mpz_init_set_ui(A, (unsigned long)a);
    mpz_init_set_ui(B, (unsigned long)b);
    mpz_init(P);
    mpz_mul(P, A, B);
    mpz_fdiv_q_2exp(P, P, 64); // P >>= 64
    uint64_t hi = (uint64_t)mpz_get_ui(P);
    mpz_clears(A, B, P, NULL);
    return hi;
}

int main(void) {
    const uint64_t xs[] = {
        0, 1, 2, 10,
        0x8000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL,
        0x0123456789ABCDEFULL, 0xDEADBEEFCAFEBABEULL};
    const int n = (int)(sizeof(xs) / sizeof(xs[0]));

    // umulHi vs GMP, across the sign boundary.
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            uint64_t a = xs[i], b = xs[j];
            uint64_t expected = umulhi_gmp(a, b);
            uint64_t got = (uint64_t)umulHi_64_64x64((int64_t)a, (int64_t)b);
            CHECK(got == expected, "umulHi(%llx, %llx) = %llx, expected %llx",
                  (unsigned long long)a, (unsigned long long)b,
                  (unsigned long long)got, (unsigned long long)expected);
        }
    }

    // udiv / urem unsigned semantics (signed division of -1 would differ).
    CHECK((uint64_t)udiv_64_64x64((int64_t)0xFFFFFFFFFFFFFFFFULL, 2) == 0x7FFFFFFFFFFFFFFFULL, "udiv");
    CHECK((uint64_t)urem_64_64x64((int64_t)0xFFFFFFFFFFFFFFFFULL, 2) == 1, "urem");

    // ucmp across the sign boundary.
    CHECK(ucmp_int_64x64((int64_t)0x8000000000000000ULL, 1) == 1, "ucmp 2^63 > 1");
    CHECK(ucmp_int_64x64(1, (int64_t)0x8000000000000000ULL) == -1, "ucmp 1 < 2^63");
    CHECK(ucmp_int_64x64(-1, -1) == 0, "ucmp eq");
    CHECK(ucmp_int_64x64((int64_t)0xFFFFFFFFFFFFFFFFULL, 0) == 1, "ucmp 2^64-1 > 0");

    // clz, including the guarded zero case.
    CHECK(clz_int_64(0) == 64, "clz(0)");
    CHECK(clz_int_64(1) == 63, "clz(1)");
    CHECK(clz_int_64((int64_t)0x8000000000000000ULL) == 0, "clz(2^63)");

    // ushr (logical), hi32, lo32.
    CHECK((uint64_t)ushr_64_64((int64_t)0xFFFFFFFFFFFFFFFFULL, 1) == 0x7FFFFFFFFFFFFFFFULL, "ushr");
    CHECK((uint64_t)hi32_64((int64_t)0xDEADBEEFCAFEBABEULL) == 0xDEADBEEFULL, "hi32");
    CHECK((uint64_t)lo32_64((int64_t)0xDEADBEEFCAFEBABEULL) == 0xCAFEBABEULL, "lo32");

    if (failures == 0) {
        printf("tier0: all checks passed\n");
        return 0;
    }
    fprintf(stderr, "tier0: %d failure(s)\n", failures);
    return 1;
}

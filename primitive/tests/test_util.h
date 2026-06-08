// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_TEST_UTIL_H
#define DECIMAL128C_TEST_UTIL_H

#include <stdint.h>
#include <stdio.h>

#include <gmp.h>

// Minimal harness. Each test .c defines `static int failures = 0;`; CHECK
// increments it and reports. main returns `failures != 0` (CTest keys on it).
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

// Set an mpz to the unsigned value of a single limb (LP64: unsigned long = 64).
static inline void mpz_set_u64v(mpz_t z, int64_t v) {
    mpz_set_ui(z, (unsigned long)(uint64_t)v);
}

// Set an mpz to the unsigned 128-bit value of two ascending limbs.
static inline void mpz_set_u128v(mpz_t z, int64_t dw0, int64_t dw1) {
    mpz_t lo;
    mpz_init(lo);
    mpz_set_ui(z, (unsigned long)(uint64_t)dw1);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(lo, (unsigned long)(uint64_t)dw0);
    mpz_add(z, z, lo);
    mpz_clear(lo);
}

// Set an mpz to the unsigned 256-bit value of four ascending limbs.
static inline void mpz_set_u256v(mpz_t z, int64_t dw0, int64_t dw1, int64_t dw2, int64_t dw3) {
    mpz_t t;
    mpz_init(t);
    mpz_set_ui(z, (unsigned long)(uint64_t)dw3);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (unsigned long)(uint64_t)dw2);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (unsigned long)(uint64_t)dw1);
    mpz_add(z, z, t);
    mpz_mul_2exp(z, z, 64);
    mpz_set_ui(t, (unsigned long)(uint64_t)dw0);
    mpz_add(z, z, t);
    mpz_clear(t);
}

// Extract the low n ascending 64-bit limbs of a nonnegative mpz into out.
static inline void mpz_get_limbs(mpz_t v, int64_t *out, int n) {
    mpz_t t;
    mpz_init_set(t, v);
    for (int i = 0; i < n; i++) {
        out[i] = (int64_t)(uint64_t)mpz_get_ui(t); // low 64 bits (LP64)
        mpz_fdiv_q_2exp(t, t, 64);
    }
    mpz_clear(t);
}

// Expected Residue for remainder R against modulus mod (mod even):
// 0 EXACT, 1 LT_HALF, 2 HALF, 3 GT_HALF -- the (round<<1)|sticky encoding.
static inline int expected_residue(mpz_t R, mpz_t mod) {
    if (mpz_sgn(R) == 0) {
        return 0;
    }
    mpz_t half;
    mpz_init(half);
    mpz_fdiv_q_2exp(half, mod, 1); // mod / 2
    int c = mpz_cmp(R, half);
    mpz_clear(half);
    return (c < 0) ? 1 : (c == 0) ? 2 : 3;
}

#endif

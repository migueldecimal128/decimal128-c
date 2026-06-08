// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_VERIFY_H
#define DECIMAL128C_PRIMITIVE_VERIFY_H

// The three internal-state mechanisms (XPlatformCoreArchitecture Section 9).
//
//   verify(msg, cond)  - compile-time-gated state assertion (Section 9.1): a
//                        parenthesized macro, compiled to nothing when
//                        VERIFY_ENABLED is 0.
//   demand(msg, cond)  - runtime precondition that survives into production
//                        (Section 9.2); routes through impossible on failure.
//   impossible(msg)    - unconditional abort for unreachable code (Section
//                        9.3); noreturn (the C spelling of Swift's -> Never).
//
// The empty string "" is the legal way to omit a message (the regime
// prohibits defaulting it). msg comes first to match the other cores'
// verify/demand argument order; cond is a plain expression (not a closure).

#ifndef VERIFY_ENABLED
#define VERIFY_ENABLED 1
#endif

#if defined(__GNUC__) || defined(__clang__)
#define PRIM_NORETURN __attribute__((noreturn))
#else
#define PRIM_NORETURN _Noreturn
#endif

PRIM_NORETURN void impossible(const char *msg);

#define demand(msg, cond)            \
    do {                             \
        if (!(cond)) {               \
            impossible(msg);         \
        }                            \
    } while (0)

#if VERIFY_ENABLED
#define verify(msg, cond)            \
    do {                             \
        if (!(cond)) {               \
            impossible(msg);         \
        }                            \
    } while (0)
#else
#define verify(msg, cond) ((void)0)
#endif

#endif

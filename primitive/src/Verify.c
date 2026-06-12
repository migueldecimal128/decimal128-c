// SPDX-License-Identifier: MIT
#include "Verify.h"

#include <stdio.h>
#include <stdlib.h>

// impossible aborts (Section 9.3). abort() is noreturn, so control never
// returns -- the C realization of "does not return" (sanctioned divergence #7).
void impossible(const char *msg) {
    fprintf(stderr, "impossible: %s\n", (msg && msg[0]) ? msg : "(unreachable)");
    abort();
}

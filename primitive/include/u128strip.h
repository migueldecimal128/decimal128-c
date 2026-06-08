// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_PRIMITIVE_U128STRIP_H
#define DECIMAL128C_PRIMITIVE_U128STRIP_H

#include <stdint.h>

#include "stripped128stripcount.h"

// Strips up to maxToStrip trailing zero decimal digits from c (D18, D20). Bulk
// removal goes through the exact-remainder Barrett pow10 unit in chunks of
// BARRETT_POW10_MAX; a nonzero remainder ends the bulk phase and a dword tail
// helper finishes the job. Precondition: c is nonzero.
Stripped128StripCount strip_s128sc_128(int64_t cDw0, int64_t cDw1, int maxToStrip);

#endif

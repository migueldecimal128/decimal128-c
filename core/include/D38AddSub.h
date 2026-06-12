// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_D38ADDSUB_H
#define DECIMAL128C_CORE_D38ADDSUB_H

#include "D38.h"

// D38 add / subtract (round-half-even, no flags).
D38 d38_add(D38 x, D38 y);
D38 d38_subtract(D38 x, D38 y);

#endif

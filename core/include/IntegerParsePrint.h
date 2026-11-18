// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_INTEGERPARSEPRINT_H
#define DECIMAL128C_CORE_INTEGERPARSEPRINT_H

#include <stdint.h>

#include "U128.h"

// Integer -> ASCII rendering for D128Print. The scratch is a uint8_t[64]
// (no heap, §4.7.2). Each
// renderer writes the low digitPrintCount decimal digits of value into ascii,
// right-aligned ending just before (off + digitPrintCount).

void uIntToASCII(int digitPrintCount, int u, uint8_t *ascii, int off);
// Render the low `digitPrintCount` decimal digits of `value` into `ascii`
// starting at `off`. Returns `digitPrintCount`.
void u64ToASCII(int digitPrintCount, int64_t value, uint8_t *ascii, int off);
// Render the low `digitPrintCount` decimal digits of `value` into `ascii`
// starting at `off`. Returns `digitPrintCount`.
void u128ToASCII(int digitPrintCount, U128 value, uint8_t *ascii, int off);
void renderTailDigitsBeforeIndex(int renderDigitCount, int64_t value, uint8_t *ascii, int offMaxx);

#endif

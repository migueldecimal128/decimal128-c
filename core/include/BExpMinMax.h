// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_BEXPMINMAX_H
#define DECIMAL128C_CORE_BEXPMINMAX_H

// Conservative lower/upper bounds on the binary exponent of a finite decimal
// value x = coeff * 10^qExp (BExpMinMax.swift). Used by the magnitude compare
// to bracket two values by their binary exponent before an exact alignment.
//
// log2(10) is approximated in fixed point at 2^32; the qExp * LOG2_10 product
// genuinely exceeds 2^31, so the intermediates are int64_t (the documented
// "look closer before narrowing" case, CCorePort.md §7). bitLen / qExp are the
// int32 in-memory scalars; the returned bound fits int.

// Lower bound: returns bExpMin <= floor(log2(|x|)). Branch-free.
int calcBExpMin(int bitLen, int qExp);

// Upper bound: returns bExpMax >= floor(log2(|x|)). Branch-free.
int calcBExpMax(int bitLen, int qExp);

#endif

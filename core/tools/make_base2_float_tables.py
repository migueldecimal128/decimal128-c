#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 MiguelDecimal128
# SPDX-License-Identifier: MIT
"""Writes the constants of the base-2 float kernel: ln 2, pi and 1/pi, each 12 64-bit
words, least significant first, the top bit of the last word set, and 1/pi to 338
words for the reduction of sin, cos and tan of any decimal128. Run from the
repository root:

    python3 core/tools/make_base2_float_tables.py > core/src/Base2FloatTables.h
"""
from decimal import Decimal as D, getcontext

getcontext().prec = 300


def arctan_inverse(n):
    total, term, k = D(0), D(1) / n, 1
    while term > D(10) ** -290:
        total += term / k if k % 4 == 1 else -term / k
        term /= n * n
        k += 2
    return total


PI = 4 * (4 * arctan_inverse(5) - arctan_inverse(239))


def twelve_words(x, fraction_bit_count):
    v = int((x * D(2) ** fraction_bit_count).to_integral_value())
    assert 2**767 <= v < 2**768
    return [(v >> (64 * i)) & (2**64 - 1) for i in range(12)]


# 1 / pi, in whole numbers: 10^6111 / pi leaves at least 19 words after the point.
INV_PI_WORD_COUNT = 338
INV_PI_BIT_COUNT = 64 * INV_PI_WORD_COUNT + 128


def arctan_inverse_bits(n):
    total, term, k = 0, 2**INV_PI_BIT_COUNT // n, 1
    while term:
        total += term // k if k % 4 == 1 else -(term // k)
        term //= n * n
        k += 2
    return total


def inv_pi_words():
    pi = 4 * (4 * arctan_inverse_bits(5) - arctan_inverse_bits(239))
    v = 2 ** (INV_PI_BIT_COUNT + 64 * INV_PI_WORD_COUNT) // pi
    return [(v >> (64 * j)) & (2**64 - 1) for j in range(INV_PI_WORD_COUNT)]


def rows(words):
    return ["    " + ", ".join("0x%016xu" % w for w in words[i:i + 4]) for i in range(0, len(words), 4)]


def tables_header():
    out = ["// SPDX-FileCopyrightText: 2026 MiguelDecimal128",
           "// SPDX-License-Identifier: MIT",
           "#ifndef DECIMAL128C_CORE_BASE2FLOATTABLES_H",
           "#define DECIMAL128C_CORE_BASE2FLOATTABLES_H",
           "",
           "// Constants of the base-2 float kernel, 12 words, least significant first, the top bit of",
           "// the last word set. Written by core/tools/make_base2_float_tables.py.",
           "",
           "#include <stdint.h>",
           ""]
    for comment, name, x, bits in (("ln 2, 768 fraction bits", "LN2", D(2).ln(), 768),
                                    ("pi / 4, 768 fraction bits (pi with the exponent 2)", "PI", PI, 766)):
        r = rows(twelve_words(x, bits))
        out += ["// " + comment, "static const uint64_t BASE2_FLOAT_%s[12] = {" % name]
        out += [line + ("," if i < len(r) - 1 else "};") for i, line in enumerate(r)]
        out.append("")
    out += ["// 1/pi, 338 words (21,632 fraction bits), for the reduction of sin, cos and tan of any decimal128:",
            "// the multiply keeps the window of it that matters (turns), and the fixed-point path the top 8 words",
            "#define BASE2_FLOAT_INV_PI_WORDS %d" % INV_PI_WORD_COUNT,
            "static const uint64_t BASE2_FLOAT_INV_PI[BASE2_FLOAT_INV_PI_WORDS] = {"]
    out += [line + "," for line in rows(inv_pi_words())]
    out += ["};", "", "#endif"]
    print("\n".join(out))


if __name__ == "__main__":
    tables_header()

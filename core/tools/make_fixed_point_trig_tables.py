#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Writes core/include/FixedPointTrigTables.h: the fixed-point constants of the
half-revolution functions (FixedPointTrig.c), from python-flint 0.9.0 (Arb ball
arithmetic, 640 bits), each rounded to nearest. Run from the repository root:

    python3 core/tools/make_fixed_point_trig_tables.py > core/include/FixedPointTrigTables.h
"""
import flint

flint.ctx.prec = 640
ONE = flint.arb(1)


def words(v, frac_bits, n):
    """v (an arb, 0 <= v < 2^(64n - frac_bits)) rounded to nearest, as n words, least significant first."""
    scaled = v * flint.arb(2) ** frac_bits
    lo = (scaled - flint.arb(1) / 2).ceil().unique_fmpz()   # floor(scaled + 1/2), checked unique
    hi = (scaled + flint.arb(1) / 2).floor().unique_fmpz()
    assert lo == hi, "rounding not decided at this precision"
    k = int(lo)
    assert 0 <= k < 1 << (64 * n)
    return [(k >> (64 * i)) & ((1 << 64) - 1) for i in range(n)]


def row(ws):
    return "{" + ", ".join("0x%016xu" % w for w in ws) + "}"


def table(name, comment, values):
    print("// " + comment)
    print("static const uint64_t %s[%d][3] = {" % (name, len(values)))
    for v in values:
        print("    " + row(words(v, 192, 3)) + ",")
    print("};")


def floor_words(v, frac_bits, n):
    """v rounded down, as n words, least significant first."""
    k = int((v * flint.arb(2) ** frac_bits).floor().unique_fmpz())
    return [(k >> (64 * i)) & ((1 << 64) - 1) for i in range(n)]


pi = flint.arb.pi()
print("// SPDX-License-Identifier: MIT")
print("// Fixed-point constants of the half-revolution functions (FixedPointTrig.c), least")
print("// significant word first, 192 fraction bits, rounded to nearest: written by")
print("// core/tools/make_fixed_point_trig_tables.py (python-flint 0.9.0, 640 bits).")
print("#ifndef FIXED_POINT_TRIG_TABLES_H")
print("#define FIXED_POINT_TRIG_TABLES_H")
print("#include <stdint.h>")
print("// pi / 4")
print("static const uint64_t TRIG_PI_OVER_4[3] = " + row(words(pi / 4, 192, 3)) + ";")
print("// 1/pi, 512 fraction bits, rounded down")
print("static const uint64_t TRIG_INV_PI[8] = " + row(floor_words(1 / pi, 512, 8)) + ";")
table("TRIG_SIN", "sin(pi j / 1024), j from 0 to 256", [(pi * j / 1024).sin() for j in range(257)])
table("TRIG_VERS", "1 - cos(pi j / 1024), j from 0 to 256", [ONE - (pi * j / 1024).cos() for j in range(257)])
print("#endif")

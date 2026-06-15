// SPDX-License-Identifier: MIT
#include "DivBarrett.h"

#include "DivPow10Barrett.h" // divPow10_q128res_128_barrett, divPow10_q256res_256_barrett, BARRETT_POW10_MAX
#include "Residue.h"         // residueMerge
#include "U128Arith.h"       // fromLoHi_128_64x64, isZero_bool_128
#include "U256.h"
#include "Verify.h"

static int imin(int a, int b) { return a < b ? a : b; }

static bool u256HiZero(U256 x) { return isZero_bool_128(x.dw2, x.dw3); }

// Core composition over the primitive Barrett divPow10 unit: the chunked loop
// that chains BARRETT_POW10_MAX-sized steps for pow10 up to 77, merging the
// per-step residues. The single-step divide-and-classify kernels live in the
// primitive DivPow10Barrett unit (D41/D42); this loop is strategy (D16) and
// stays Core.
Quot128Residue div_256_pow10_q128res_barrett_loop(U256 x, int pow10) {
    verify("", pow10 >= 0 && pow10 <= 77);
    int pow10Remaining = pow10;
    Residue residue = RESIDUE_EXACT;
    U256 t256 = x;
    while (!u256HiZero(t256) && pow10Remaining > 0) {
        int pow10Step = imin(pow10Remaining, BARRETT_POW10_MAX);
        Quot256Residue qr = divPow10_q256res_256_barrett(t256.dw0, t256.dw1, t256.dw2, t256.dw3, pow10Step);
        U256 q256 = {.dw0 = qr.quotDw0, .dw1 = qr.quotDw1, .dw2 = qr.quotDw2, .dw3 = qr.quotDw3};
        t256 = q256;
        residue = residueMerge(qr.residue, residue);
        pow10Remaining -= BARRETT_POW10_MAX;
    }
    demand("", u256HiZero(t256));
    U128 t128 = {.dw0 = t256.dw0, .dw1 = t256.dw1};
    while (pow10Remaining > 0) {
        int pow10Step = imin(pow10Remaining, BARRETT_POW10_MAX);
        Quot128Residue qr = divPow10_q128res_128_barrett(t128.dw0, t128.dw1, pow10Step);
        t128 = fromLoHi_128_64x64(qr.quotDw0, qr.quotDw1);
        residue = residueMerge(qr.residue, residue);
        pow10Remaining -= BARRETT_POW10_MAX;
    }
    Quot128Residue r = {.quotDw0 = t128.dw0, .quotDw1 = t128.dw1, .residue = residue};
    return r;
}

// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdio.h>

#include "BasicFinance.h"
#include "D128.h"
#include "D128ArithAddSub.h"
#include "D128ArithCompare.h"
#include "D128NonComputational.h"
#include "D128Parse.h"

// Ported from the Kotlin-legacy TestFinance. Tolerance-based (finance is inexact
// and irr is iterative); the Core finance ops are byte-identical compositions of
// d128 arithmetic, so the results match the legacy expected values.
static int failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            failures++;                                           \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);  \
            fprintf(stderr, __VA_ARGS__);                         \
            fprintf(stderr, "\n");                                \
        }                                                         \
    } while (0)

static D128 P(const char *s) { return d128_parseOrNaN(s); }

static void check(const char *label, const char *expected, D128 actual, const char *tol) {
    D128 diff = d128_abs(d128_subtract_tte(actual, P(expected)));
    CHECK(d128_isLessEqual(diff, P(tol)), "%s: expected %s", label, expected);
}

int main(void) {
    D128 flows[4] = { P("-1000"), P("400"), P("500"), P("400") };

    check("simpleInterest", "150", d128_simpleInterest_tte(P("1000"), P("0.05"), P("3")), "1e-15");
    check("compoundInterest", "1628.894626777441406250", d128_compoundInterest_tte(P("1000"), P("0.05"), 10), "1e-15");
    check("effectiveAnnualRate", "0.12682503013196972066", d128_effectiveAnnualRate_tte(P("0.12"), 12), "1e-15");

    check("mortgagePayment", "1199.10105030550478918292", d128_mortgagePayment_tte(P("200000"), P("0.005"), 360), "1e-15");
    check("mortgagePayment zero-rate", "1000", d128_mortgagePayment_tte(P("12000"), P("0"), 12), "1e-15");

    AmortizationRow rows[360];
    d128_amortizationSchedule_tte(P("200000"), P("0.005"), 360, rows);
    check("amort row1 interest", "1000", rows[0].interest, "1e-10");
    check("amort final balance", "0", rows[359].balance, "0.01");

    check("presentValueAnnuity", "10621.6936288139243718", d128_presentValueAnnuity_tte(P("500"), P("0.01"), 24), "1e-15");
    check("futureValueAnnuity", "7867.2209929367732338", d128_futureValueAnnuity_tte(P("200"), P("0.005"), 36), "1e-15");

    check("npv r=0.10", "77.38542449286250939143", d128_npv_tte(P("0.10"), flows, 4), "1e-15");
    check("npv r=0.20", "-87.96296296296296296296", d128_npv_tte(P("0.20"), flows, 4), "1e-15");

    D128 irrResult = d128_irr_tte(flows, 4, P("0.1"), P("1e-10"), 200);
    CHECK(!d128_isNAN(irrResult), "IRR did not converge");
    check("irr", "0.14332259275356270085", irrResult, "1e-15");
    check("npv at irr", "0", d128_npv_tte(irrResult, flows, 4), "1e-8");

    check("mirr", "0.13490286191516542854", d128_mirr_tte(flows, 4, P("0.10"), P("0.12")), "1e-15");

    check("presentValue", "680.58319703375316322003", d128_presentValue_tte(P("1000"), P("0.08"), 5), "1e-15");
    check("futureValue", "751.8151294956800000", d128_futureValue_tte(P("500"), P("0.06"), 7), "1e-15");
    check("cagr", "0.07177346253629316421", d128_cagr_tte(P("1000"), P("2000"), 10), "1e-15");

    if (failures == 0) {
        printf("test_finance: all checks passed\n");
    }
    return failures != 0;
}

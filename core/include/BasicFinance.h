// SPDX-License-Identifier: MIT
#ifndef DECIMAL128C_CORE_BASICFINANCE_H
#define DECIMAL128C_CORE_BASICFINANCE_H

#include "D128.h"

// Financial functions built on the decimal128 Core ops (ported from the
// Kotlin-legacy BasicFinance.kt). Compositions of IEEE primitives, not IEEE
// operations themselves, so they expose no rounding/flag ladder — a single
// ties-to-even (_tte) form each, quiet.

typedef struct {
    int period;
    D128 payment;
    D128 interest;
    D128 principalPaid;
    D128 balance;
} AmortizationRow;

D128 d128_simpleInterest_tte(D128 principal, D128 rate, D128 periods);
D128 d128_compoundInterest_tte(D128 principal, D128 rate, int numPeriods);
D128 d128_effectiveAnnualRate_tte(D128 nominalRate, int timesPerYear);
D128 d128_mortgagePayment_tte(D128 principal, D128 periodicRate, int numPayments);
// Fills out[0..numPayments-1]; the caller allocates `out`.
void d128_amortizationSchedule_tte(D128 principal, D128 periodicRate, int numPayments, AmortizationRow *out);
D128 d128_presentValueAnnuity_tte(D128 payment, D128 periodicRate, int numPeriods);
D128 d128_futureValueAnnuity_tte(D128 payment, D128 periodicRate, int numPeriods);
D128 d128_presentValue_tte(D128 futureValue, D128 rate, int numPeriods);
D128 d128_futureValue_tte(D128 presentValue, D128 rate, int numPeriods);
D128 d128_cagr_tte(D128 presentValue, D128 futureValue, int numPeriods);
D128 d128_npv_tte(D128 rate, const D128 *cashFlows, int count);
D128 d128_irr_tte(const D128 *cashFlows, int count, D128 guess, D128 tolerance, int maxIter);
D128 d128_mirr_tte(const D128 *cashFlows, int count, D128 financeRate, D128 reinvestRate);

#endif

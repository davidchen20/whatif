#pragma once

#include "config/PolicyConfig.hpp"

struct PayrollTaxes {
    double socialSecurity;
    double medicare;
    double additionalMedicare;

    double employer() const { return socialSecurity + medicare; }
    double employee() const { return employer() + additionalMedicare; }
};

struct TaxBreakdown {
    double taxableIncome = 0;
    double incomeTax = 0;
    double marginalRate = 0;
    double effectiveRate = 0;
};

class TaxSystem {
public:
    static PayrollTaxes payrollTaxes(double wages, double priorYearToDate, const PayrollConfig& config);
    static TaxBreakdown calculateTaxes(double annualIncome, FilingStatus status,
                                       const PolicyConfig& policy);
    static double accruedTax(double yearToDateIncome, int monthOfYear,
                             FilingStatus status, const PolicyConfig& policy);
};

#pragma once
#include "HealthcareConfig.hpp"
#include "PayrollConfig.hpp"
#include "TaxConfig.hpp"

struct PolicyConfig {
    // Income taxation
    double incomeTaxRate = 0.20;

    // Unemployment insurance
    bool unemploymentBenefitsEnabled = true;
    double monthlyUnemploymentBenefit = 1000.0;

    // Universal basic income
    bool ubiEnabled = false;
    double monthlyUBI = 0.0;
    TaxConfig tax;
    PayrollConfig payroll;
    HealthcareConfig healthcare;
    void validate() const;
};

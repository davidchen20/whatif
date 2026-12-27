#pragma once

struct PolicyConfig {
    // Income taxation
    double incomeTaxRate = 0.20;

    // Unemployment insurance
    bool unemploymentBenefitsEnabled = true;
    double monthlyUnemploymentBenefit = 1000.0;

    // Universal basic income
    bool ubiEnabled = false;
    double monthlyUBI = 0.0;
};

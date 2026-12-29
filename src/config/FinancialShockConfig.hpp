#pragma once

struct FinancialShockConfig {
    double monthlyMedicalProbability = 0.01;
    double monthlyRepairProbability = 0.02;
    double monthlyOtherProbability = 0.01;

    double medianMedicalCost = 2000;
    double medianRepairCost = 1000;
    double medianOtherCost = 500;
    double costLogStdDev = 0.5; // Zero gives fixed costs at the medians.

    void validate() const;
};

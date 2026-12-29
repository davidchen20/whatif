#pragma once

#include <vector>

struct EarningsRecord {
    double yearWages = 0;
    int credits = 0;
    std::vector<double> highestYears;
    double monthlyBenefit = 0;
    double employeeTax = 0;
};

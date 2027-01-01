#pragma once
#include <vector>

struct MortalityConfig {
    // Empty disables mortality. Last entry applies to all higher ages.
    std::vector<double> annualProbability;
    static MortalityConfig ssa2023();
    void validate() const;
    double monthlyProbability(int age) const;
};

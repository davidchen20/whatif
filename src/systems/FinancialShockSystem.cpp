#include "FinancialShockSystem.hpp"
#include <cmath>
#include <stdexcept>

void FinancialShockConfig::validate() const {
    for (double probability : {monthlyMedicalProbability, monthlyRepairProbability, monthlyOtherProbability}) {
        if (!(probability >= 0 && probability <= 1))
            throw std::invalid_argument("Monthly shock probabilities must be in [0, 1]");
    }
    for (double value : {medianMedicalCost, medianRepairCost, medianOtherCost, costLogStdDev}) {
        if (!std::isfinite(value) || value < 0)
            throw std::invalid_argument("Shock costs and spread must be finite and nonnegative");
    }
}

void FinancialShockSystem::applyShocks(Person& person, const FinancialShockConfig& config,
                                       std::mt19937& rng) {
    auto& unexpected = person.monthlyExpenses.unexpected;
    unexpected = 0;
    person.medicalShock = 0;
    if (person.age < 18) return;

    std::normal_distribution<double> severity;
    auto apply = [&](double probability, double median) {
        if (median == 0 || !std::bernoulli_distribution(probability)(rng)) return;
        unexpected += median * std::exp(config.costLogStdDev * severity(rng));
    };
    apply(config.monthlyMedicalProbability, config.medianMedicalCost);
    person.medicalShock = unexpected;
    apply(config.monthlyRepairProbability, config.medianRepairCost);
    apply(config.monthlyOtherProbability, config.medianOtherCost);
    if (!std::isfinite(unexpected))
        throw std::range_error("Unexpected expenses outside representable range");
}

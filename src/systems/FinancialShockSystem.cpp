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
                                       const KeyedRandom& rng) {
    auto& unexpected = person.monthlyExpenses.unexpected;
    unexpected = 0;
    person.medicalShock = 0;
    if (person.age < 18) return;

    using Event = RandomEvent;
    auto apply = [&](double probability, double median, Event occurs, Event severity) {
        if (median == 0 || rng.uniform(person.id, occurs) >= probability) return;
        unexpected += median * std::exp(config.costLogStdDev * rng.normal(person.id, severity));
    };
    apply(config.monthlyMedicalProbability, config.medianMedicalCost, Event::Medical, Event::MedicalCost);
    person.medicalShock = unexpected;
    apply(config.monthlyRepairProbability, config.medianRepairCost, Event::Repair, Event::RepairCost);
    apply(config.monthlyOtherProbability, config.medianOtherCost, Event::Other, Event::OtherCost);
    if (!std::isfinite(unexpected))
        throw std::range_error("Unexpected expenses outside representable range");
}

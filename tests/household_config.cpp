#include "config/ScenarioConfig.hpp"
#include <cmath>
#include <stdexcept>

void checkDistribution(const auto& distribution) {
    double sum = 0;
    for (const auto& [key, weight] : distribution) {
        if (!(weight >= 0 && weight <= 1)) throw std::runtime_error("Invalid weight");
        sum += weight;
    }
    if (std::abs(sum - 1) > 1e-9) throw std::runtime_error("Weights must sum to one");
}

int main() {
    const ScenarioConfig baseline;
    const auto& [composition, finance, support, moves, marriageProbability, partnerships] = baseline.households;
    if (partnerships.enabled() || marriageProbability != 0) throw std::runtime_error("Unexpected marriage probability default");
    if (moves.enabled || moves.moveOutProbability != .02 ||
        moves.studentMultiplier != .5 || moves.returnProbability != .5)
        throw std::runtime_error("Unexpected independent living defaults");
    checkDistribution(composition.householdSizeDistribution);
    checkDistribution(composition.householdTypeDistribution);
    checkDistribution(composition.childrenDistribution);
    checkDistribution(composition.parentAgeGapDistribution);
    checkDistribution(composition.partnerAgeGapDistribution);
    for (const auto& [type, weight] : composition.householdTypeDistribution)
        checkDistribution(finance.contributionStrategyDistribution.at(type));

    if (composition.householdSizeDistribution.at(1) !=
        composition.householdTypeDistribution.at(HouseholdType::Single))
        throw std::runtime_error("Inconsistent single household targets");

    auto variant = baseline;
    variant.households.support.supportObligations[RelationshipType::Parent] = SupportObligation::None;
    if (support.supportObligations.at(RelationshipType::Parent) != SupportObligation::Mandatory ||
        support.supportObligations.at(RelationshipType::Child) != SupportObligation::Voluntary)
        throw std::runtime_error("Expected independent directional support defaults");
}

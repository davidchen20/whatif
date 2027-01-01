#pragma once

#include "config/HouseholdConfig.hpp"
#include "simulation/KeyedRandom.hpp"
#include "systems/Consumption.hpp"

namespace PartnershipSystem {
void settle(std::vector<Person>& people, std::vector<Household>& homes,
            std::vector<Relationship>& links, int& nextHomeId, const HouseholdConfig& config,
            const KeyedRandom& rng, MonthlyFlows& flows);
}

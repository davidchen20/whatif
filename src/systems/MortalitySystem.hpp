#pragma once
#include "config/MortalityConfig.hpp"
#include "agents/Household.hpp"
#include "agents/Relationship.hpp"
#include "simulation/KeyedRandom.hpp"
#include "systems/Consumption.hpp"

namespace MortalitySystem {
void settle(std::vector<Person>& people, std::vector<Household>& homes,
            std::vector<Relationship>& links, const MortalityConfig& config,
            const KeyedRandom& rng, int month, MonthlyFlows& flows, bool familyPlacement = false);
}

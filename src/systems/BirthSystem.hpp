#pragma once
#include "config/BirthConfig.hpp"
#include "config/HouseholdConfig.hpp"
#include "simulation/KeyedRandom.hpp"
#include "systems/Consumption.hpp"

namespace BirthSystem {
void settle(std::vector<Person>& people, std::vector<Household>& homes,
            std::vector<Relationship>& links, const BirthConfig& births,
            const FinancialSupportConfig& support, const KeyedRandom& rng, int month, MonthlyFlows& flows);
}

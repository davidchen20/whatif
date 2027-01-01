#pragma once

#include "config/HouseholdConfig.hpp"
#include "simulation/KeyedRandom.hpp"
#include "systems/Consumption.hpp"

namespace IndependentLiving {
// Called after existing obligations and bill splits, before borrowing or joint settlement.
void settle(std::vector<Person>&, const std::vector<Household>&, const std::vector<Relationship>&,
            const HouseholdConfig&, MonthlyFlows&, const KeyedRandom&, const std::vector<IndividualExpenses>& standalone);
void applyMoves(std::vector<Person>&, std::vector<Household>&, const std::vector<Relationship>&, int& nextHomeId, MonthlyFlows&);
}

#pragma once

#include "config/HealthcareConfig.hpp"
#include "config/HouseholdConfig.hpp"
#include "config/EducationConfig.hpp"
#include "systems/Consumption.hpp"
#include "simulation/KeyedRandom.hpp"

class HouseholdSystem {
public:
    static void removeMember(Household&, int id, const std::vector<Person>&);
    static void addMember(Household&, int id, const std::vector<Person>&);
    static std::map<int, double> forecastBills(Household home, const std::vector<Person>&,
                                              const std::vector<IndividualExpenses>&);
    // Called once after taxes, benefits and shocks for the entire population.
    static void settleMonth(std::vector<Person>& people, std::vector<Household>& homes,
                            const std::vector<Relationship>& relationships,
                            const HouseholdConfig& config, const LivingCosts& costs,
                            const EducationConfig& education, MonthlyFlows& flows, const KeyedRandom& rng,
                            const HealthcareConfig& healthcare = {});
};

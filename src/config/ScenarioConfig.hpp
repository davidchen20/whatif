#pragma once

#include "config/EducationConfig.hpp"
#include "config/EmploymentConfig.hpp"
#include "config/MortalityConfig.hpp"
#include "config/FinancialShockConfig.hpp"
#include "config/HouseholdConfig.hpp"
#include "config/PolicyConfig.hpp"
#include "config/PopulationConfig.hpp"
#include "systems/Consumption.hpp"

struct ScenarioConfig {
    PopulationConfig population;
    EmploymentConfig employment;
    EducationConfig education;
    FinancialShockConfig shocks;
    PolicyConfig policy;
    LivingCosts costs;
    HouseholdConfig households;
    bool useHouseholds = false;
    MortalityConfig mortality;
    void validate() const;
};

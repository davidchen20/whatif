#pragma once

#include "agents/Person.hpp"
#include "config/FinancialShockConfig.hpp"
#include "simulation/KeyedRandom.hpp"

class FinancialShockSystem {
    public:
        static void applyShocks(Person& person, const FinancialShockConfig& config, const KeyedRandom& rng);
};
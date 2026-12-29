#pragma once

#include "agents/Person.hpp"
#include "config/FinancialShockConfig.hpp"
#include <random>

class FinancialShockSystem {
    public:
        static void applyShocks(Person& person, const FinancialShockConfig& config, std::mt19937& rng);
};
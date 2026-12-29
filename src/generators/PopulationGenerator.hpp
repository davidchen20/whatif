#pragma once

#include "agents/Person.hpp"
#include "config/PopulationConfig.hpp"
#include "config/EmploymentConfig.hpp"
#include "systems/EmploymentSystem.hpp"
#include <vector>

class PopulationGenerator {
    public:
        static std::vector<Person> generate(int size, unsigned int seed, const PopulationConfig& populationConfig = {}, const EmploymentConfig& employmentConfig = {});
};

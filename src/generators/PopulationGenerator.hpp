#pragma once

#include "agents/Person.hpp"
#include "config/PopulationConfig.hpp"
#include <vector>

class PopulationGenerator {
    public:
        static std::vector<Person> generate(int size, unsigned int seed, const PopulationConfig& config = {});
};

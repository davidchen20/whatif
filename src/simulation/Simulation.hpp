#pragma once

#include "agents/Person.hpp"
#include "config/PopulationConfig.hpp"
#include <vector>

class Simulation {
    private:
        std::vector<Person> population;
        int currentMonth = 0;

    public:
        void initializePopulation(int populationSize, unsigned int seed, const PopulationConfig& config = {});
        void step();
        void run(int months);
};

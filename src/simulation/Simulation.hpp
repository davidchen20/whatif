#pragma once

#include "agents/Person.hpp"
#include "config/PopulationConfig.hpp"
#include "systems/Consumption.hpp"
#include <vector>

class Simulation {
    private:
        std::vector<Person> population;
        LivingCosts costs;
        MonthlyFlows flows;
        int currentMonth = 0;

    public:
        Simulation() = default;
        explicit Simulation(const LivingCosts& settings) : costs(settings) { costs.validate(); }
        const MonthlyFlows& monthlyFlows() const { return flows; }
        const std::vector<Person>& people() const { return population; }

        void initializePopulation(int populationSize, unsigned int seed, const PopulationConfig& config = {});
        void step();
        void run(int months);
};

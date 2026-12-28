#pragma once

#include "agents/Person.hpp"
#include "agents/Government.hpp"
#include "config/PolicyConfig.hpp"
#include "config/PopulationConfig.hpp"
#include "systems/Consumption.hpp"
#include "statistics/Statistics.hpp"
#include <vector>

class Simulation {
    private:
        std::vector<MonthlyStatistics> history;
        std::vector<Person> population;
        Government government;
        PolicyConfig policy;
        LivingCosts costs;
        MonthlyFlows flows;
        int currentMonth = 0;

    public:
        Simulation() = default;
        explicit Simulation(const LivingCosts& settings) : costs(settings) { costs.validate(); }
        const MonthlyFlows& monthlyFlows() const { return flows; }
        const std::vector<Person>& people() const { return population; }
        const Government& getGovernment() const { return government; }

        void initializePopulation(int populationSize, unsigned int seed, const PopulationConfig& config = {});
        void updatePolicy(const PolicyConfig& policy);
        void step();
        void run(int months);
        MonthlyStatistics collectStatistics() const;

        void exportCsv() const;
};

#pragma once

#include "config/ScenarioConfig.hpp"
#include "config/EducationConfig.hpp"
#include "config/FinancialShockConfig.hpp"
#include "agents/Person.hpp"
#include "agents/Government.hpp"
#include "config/PolicyConfig.hpp"
#include "config/PopulationConfig.hpp"
#include "config/EmploymentConfig.hpp"
#include "systems/Consumption.hpp"
#include "statistics/Statistics.hpp"
#include <filesystem>
#include <vector>
#include <random>

class Simulation {
    private:
        std::vector<MonthlyStatistics> history;
        std::vector<Person> population;
        std::vector<Household> homes;
        std::vector<Relationship> links;
        std::mt19937 supportRng;
        std::optional<HouseholdConfig> householdConfig;
        Government government;
        PolicyConfig policy;
        EmploymentConfig employment;
        EducationConfig education;
        std::mt19937 educationRng;
        FinancialShockConfig shocks;
        std::mt19937 shockRng;
        LivingCosts costs;
        MonthlyFlows flows;
        unsigned populationSeed = 0;
        int currentMonth = 0;

        std::mt19937 rng;

    public:
        Simulation() = default;
        explicit Simulation(const LivingCosts& settings) : costs(settings) { costs.validate(); }
        const MonthlyFlows& monthlyFlows() const { return flows; }
        const std::vector<Person>& people() const { return population; }
        const std::vector<Household>& households() const { return homes; }
        const std::vector<Relationship>& relationships() const { return links; }
        const Government& getGovernment() const { return government; }

        void initializePopulation(int populationSize, unsigned int seed,
            const PopulationConfig& populationConfig = {}, const EmploymentConfig& employmentConfig = {},
            const EducationConfig& educationConfig = {}, const FinancialShockConfig& shockConfig = {},
            std::optional<HouseholdConfig> households = std::nullopt);
        void updatePolicy(const PolicyConfig& policy);
        void step();
        void run(int months);
        MonthlyStatistics collectStatistics() const;

        const std::vector<MonthlyStatistics>& monthlyHistory() const { return history; }
        void exportCsv(const std::filesystem::path& filename = "statistics.csv") const;
};

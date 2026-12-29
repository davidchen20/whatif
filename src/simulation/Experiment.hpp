#pragma once

#include "config/ScenarioConfig.hpp"
#include "statistics/Statistics.hpp"
#include <filesystem>
#include <map>
#include <string>
#include <vector>

class Experiment {
public:
    Experiment(int populationSize, unsigned int seed, int months);

    void addScenario(std::string name, ScenarioConfig config);
    void run();
    const std::vector<MonthlyStatistics>& results(const std::string& name) const;
    void exportResults(const std::filesystem::path& directory = ".") const;

private:
    int populationSize;
    unsigned int seed;
    int months;
    std::map<std::string, ScenarioConfig> scenarios;
    std::map<std::string, std::vector<MonthlyStatistics>> histories;
};

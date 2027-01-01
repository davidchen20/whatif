#pragma once

#include "config/ScenarioConfig.hpp"
#include "statistics/Statistics.hpp"
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

class Simulation;

class Experiment {
public:
    Experiment(int populationSize, unsigned int seed, int months, std::optional<int> trackedPerson = {});

    void addScenario(std::string name, ScenarioConfig config);
    // Read-only snapshots at initialization and after each settled month.
    using Observer = std::function<void(const std::string&, const Simulation&)>;
    void run(const Observer& observe = {});
    const std::vector<MonthlyStatistics>& results(const std::string& name) const;
    const std::string& personCsv(const std::string& name) const { return traces.at(name); }
    void exportResults(const std::filesystem::path& directory = ".") const;

    void exportBundle(const std::filesystem::path& directory) const;
    static Experiment loadBundle(const std::filesystem::path& directory);

private:
    int populationSize;
    unsigned int seed;
    int months;
    std::optional<int> trackedPerson;
    std::map<std::string, std::string> traces;
    std::string startedUtc;
    double elapsedSeconds = 0;
    std::map<std::string, ScenarioConfig> scenarios;
    std::map<std::string, std::vector<MonthlyStatistics>> histories;
};

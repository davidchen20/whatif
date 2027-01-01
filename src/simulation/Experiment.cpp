#include "Experiment.hpp"
#include "Simulation.hpp"
#include "generators/HouseholdGenerator.hpp"
#include "statistics/StatisticsCsv.hpp"
#include <stdexcept>
#include <utility>

Experiment::Experiment(int populationSize, unsigned int seed, int months)
    : populationSize(populationSize), seed(seed), months(months) {
    if (populationSize <= 0 || months <= 0)
        throw std::invalid_argument("Population size and months must be positive");
}

void Experiment::addScenario(std::string name, ScenarioConfig config) {
    if (name.empty() || name == "." || name == ".." ||
        name.find_first_of("/\\") != std::string::npos || name.find('\0') != std::string::npos)
        throw std::invalid_argument("Expected a scenario name without a directory");
    try {
        config.validate();
        if (config.useHouseholds) HouseholdGenerator::validateSize(populationSize, config);
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument(name + ": " + error.what());
    }
    if (!scenarios.emplace(std::move(name), std::move(config)).second)
        throw std::invalid_argument("Duplicate scenario name");
    histories.clear();
}

void Experiment::run() {
    if (scenarios.empty()) throw std::logic_error("Add a scenario before running the experiment");
    // Keep monthly summaries only, so each population can be released after its run.
    decltype(histories) completed;
    for (const auto& [name, config] : scenarios) {
        Simulation sim(config.costs);
        sim.initializePopulation(populationSize, seed, config.population, config.employment,
                                 config.education, config.shocks,
                                 config.useHouseholds ? std::optional{config.households} : std::nullopt);
        sim.updatePolicy(config.policy);
        sim.run(months);
        completed.emplace(name, sim.monthlyHistory());
    }
    histories.swap(completed);
}

const std::vector<MonthlyStatistics>& Experiment::results(const std::string& name) const {
    if (histories.empty()) throw std::logic_error("Run the experiment before reading results");
    return histories.at(name);
}

void Experiment::exportResults(const std::filesystem::path& directory) const {
    if (histories.empty()) throw std::logic_error("Run the experiment before exporting results");
    std::filesystem::create_directories(directory);
    for (const auto& [name, history] : histories)
        writeStatisticsCsv(directory / (name + ".csv"), history);
}

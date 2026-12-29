#include "simulation/Experiment.hpp"
#include "simulation/Simulation.hpp"
#include <filesystem>
#include <fstream>
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::string read(const fs::path& path) {
    std::ifstream input(path);
    check(input.good(), "Missing CSV");
    return {std::istreambuf_iterator<char>(input), {}};
}

struct Output {
    fs::path dir = fs::temp_directory_path() / ("whatif-" + std::to_string(std::random_device{}()));
    Output() { check(fs::create_directory(dir), "Could not create test directory"); }
    ~Output() { std::error_code error; fs::remove_all(dir, error); }
};
}

int main() {
    Output output;
    ScenarioConfig baseline;
    baseline.population.ageWeights = {0, 0, 0, 1};
    baseline.population.initialLaborForceParticipation = 0;
    baseline.employment.monthlyStartSearchingProbability = 0;
    baseline.shocks = {0, 1, 0};
    baseline.shocks.costLogStdDev = 0;
    baseline.costs.food[0] = 150;

    Experiment experiment(10, 42, 3);
    experiment.addScenario("baseline", baseline);
    auto ubi = baseline;
    ubi.policy.ubiEnabled = true;
    ubi.policy.monthlyUBI = 1000;
    experiment.addScenario("ubi", ubi);
    experiment.addScenario("repeat", baseline);
    experiment.run();
    const auto& base = experiment.results("baseline");
    const auto& policy = experiment.results("ubi");
    check(base.size() == 3 && policy.back().month == 3, "Missing months");
    check(base.front().totalConsumption == 20500, "Scenario costs or shocks ignored");
    check(base.front().ubiExpenditure == 0 && policy.front().ubiExpenditure == 10000,
          "UBI not isolated to its scenario");
    check(policy.front().totalIncome - base.front().totalIncome == 10000, "Incorrect income change");

    const auto directory = output.dir / "results";
    experiment.exportResults(directory);
    const auto csv = read(directory / "baseline.csv");
    check(csv.starts_with("month,employed,unemployed,"), "Missing header");
    check(csv == read(directory / "repeat.csv"), "Identical policies produced different results");
    check(csv != read(directory / "ubi.csv"), "Different policies produced identical results");

    Simulation sim(baseline.costs);
    sim.initializePopulation(10, 42, baseline.population, baseline.employment,
                             baseline.education, baseline.shocks);
    sim.run(3);
    sim.exportCsv(output.dir / "custom.csv");
    check(csv == read(output.dir / "custom.csv"), "Standalone CSV differs from scenario output");

    experiment.run();
    experiment.exportResults(directory);
    check(csv == read(directory / "baseline.csv"), "Rerun changed or appended history");
    for (const auto& name : {"baseline", "../escape", ""}) {
        try {
            experiment.addScenario(name, {});
        } catch (const std::invalid_argument&) {
            continue;
        }
        throw std::runtime_error("Accepted duplicate or invalid name");
    }
}

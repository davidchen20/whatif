#include "simulation/Experiment.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string_view>

namespace fs = std::filesystem;

namespace {
Experiment example(bool healthcare, bool mortality) {
    Experiment experiment(10000, 42, healthcare ? 12 : 120);
    ScenarioConfig baseline;
    if (mortality) {
        baseline.useHouseholds = true;
        experiment.addScenario("fixed", baseline);
        baseline.mortality = MortalityConfig::ssa2023();
        experiment.addScenario("mortality", baseline);
    } else if (healthcare) {
        baseline.useHouseholds = true;
        baseline.policy.tax.model = IncomeTaxModel::Federal2026;
        baseline.policy.payroll.enabled = true;
        baseline.policy.healthcare = {HealthcareModel::Medicare, 65, .80, 0};
        experiment.addScenario("medicare", baseline);
        baseline.policy.healthcare = {HealthcareModel::Universal, 0, 1., .03};
        experiment.addScenario("universal_healthcare", baseline);
    } else {
        experiment.addScenario("baseline", baseline);
        baseline.policy.ubiEnabled = true;
        baseline.policy.monthlyUBI = 1000;
        experiment.addScenario("ubi", baseline);
    }
    return experiment;
}

fs::path freshPath() {
    const auto id = std::chrono::system_clock::now().time_since_epoch().count();
    return fs::path("results/experiments") / std::to_string(id);
}

bool replay(const fs::path& source, const fs::path& output) {
    if (fs::exists(output)) throw std::invalid_argument("Output directory already exists");
    // A dashboard archive contains one independent bundle per scenario and seed.
    std::vector<fs::path> runs;
    if (fs::is_regular_file(source / "experiment.json")) runs.emplace_back();
    else {
        for (const auto& entry : fs::directory_iterator(source))
            if (entry.is_directory() && fs::is_regular_file(entry.path() / "experiment.json"))
                runs.push_back(entry.path().filename());
        if (runs.empty()) throw std::invalid_argument("No experiment.json found");
        std::sort(runs.begin(), runs.end());
    }

    using Bytes = std::istreambuf_iterator<char>;
    int matches = 0, mismatches = 0, missing = 0;
    for (const auto& run : runs) {
        auto experiment = Experiment::loadBundle(source / run);
        experiment.run();
        experiment.exportBundle(output / run);
        for (const auto& file : fs::recursive_directory_iterator(output / run)) {
            if (file.path().extension() != ".csv") continue;
            const auto path = file.path().lexically_relative(output);
            std::ifstream original(source / path, std::ios::binary);
            std::ifstream result(file.path(), std::ios::binary);
            if (!original) {
                ++missing;
                std::cerr << "Original unavailable: " << path << '\n';
            } else if (result && std::equal(Bytes(original), Bytes{}, Bytes(result), Bytes{})) {
                ++matches;
            } else {
                ++mismatches;
                std::cerr << "CSV differs: " << path << '\n';
            }
        }
    }
    std::cout << matches << " CSVs matched, " << mismatches << " differed, "
              << missing << " unavailable for comparison.\n";
    return mismatches == 0 && missing == 0;
}
}

int main(int argc, char** argv) try {
    const std::string_view option = argc > 1 ? argv[1] : "";
    if (option == "--replay" && (argc == 3 || argc == 4)) {
        const auto output = argc == 4 ? fs::path(argv[3]) : freshPath();
        const bool matched = replay(argv[2], output);
        std::cout << "Replay saved in " << output << '\n';
        return matched ? 0 : 2;
    }
    const bool healthcare = option == "--healthcare";
    const bool mortality = option == "--mortality";
    const int index = healthcare || mortality ? 2 : 1;
    const bool custom = argc == index + 2 && std::string_view(argv[index]) == "--output";
    if (!custom && argc != index)
        throw std::invalid_argument("Usage: whatif [--healthcare|--mortality] [--output DIR] | --replay SOURCE [DIR]");
    const auto output = custom ? fs::path(argv[index + 1]) : freshPath();
    if (fs::exists(output)) throw std::invalid_argument("Output directory already exists");
    auto experiment = example(healthcare, mortality);
    experiment.run();
    experiment.exportBundle(output);
    if (!custom && !mortality) experiment.exportResults("results");
    std::cout << "Experiment saved in " << output << '\n';
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

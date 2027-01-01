#include <cmath>
#include <limits>
#include "simulation/Experiment.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string_view>

namespace fs = std::filesystem;

namespace {
Experiment example(bool healthcare, bool mortality, BirthConfig births, bool childcare,
                   IndependentLivingConfig moves, std::optional<double> marriage, std::optional<PartnershipConfig> partnerships,
                   MigrationConfig migration) {
    Experiment experiment(10000, 42, healthcare ? 12 : 120);
    ScenarioConfig baseline;
    if (mortality || births.enabled || childcare || moves.enabled || marriage || migration.monthlyArrivals || migration.monthlyEmigrationProbability || partnerships.has_value()) {
        baseline.useHouseholds = true;
        experiment.addScenario("fixed", baseline);
        if (births.enabled) {
            baseline.births = births;
            experiment.addScenario("births", baseline);
        }
        if (mortality) {
            baseline.mortality = MortalityConfig::ssa2023();
            baseline.births.enabled = false;
            experiment.addScenario("mortality", baseline);
            if (births.enabled) {
                baseline.births = births;
                experiment.addScenario("combined", baseline);
            }
        }
        if (childcare) {
            baseline.childcare = true;
            experiment.addScenario("childcare", baseline);
        }
        if (moves.enabled) {
            baseline.households.independentLiving = moves;
            experiment.addScenario("independent_living", baseline);
        }
        if (marriage || partnerships.has_value()) {
            baseline.households.monthlyMarriageProbability = marriage.value_or(0);
            baseline.households.partnerships = partnerships.value_or(PartnershipConfig{});
            experiment.addScenario(partnerships.has_value() ? "partnerships" : "marriage", baseline);
        }
        if (migration.monthlyArrivals || migration.monthlyEmigrationProbability) {
            baseline.migration = migration;
            experiment.addScenario("migration", baseline);
        }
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
    bool healthcare = false, mortality = false, childcare = false;
    BirthConfig births;
    MigrationConfig migration;
    IndependentLivingConfig moves;
    std::optional<double> marriage;
    std::optional<PartnershipConfig> partnerships;
    int index = 1;
    while (index < argc) {
        const std::string_view flag = argv[index];
        auto readProbability = [&] {
            if (++index == argc) throw std::invalid_argument("Missing value for " + std::string(flag));
            const std::string value = argv[index];
            std::size_t used;
            double result = std::stod(value, &used);
            if (used != value.size()) throw std::invalid_argument("Invalid value for " + std::string(flag));
            return result;
        };
        if (flag == "--healthcare") healthcare = true;
        else if (flag == "--mortality") mortality = true;
        else if (flag == "--childcare") childcare = true;
        else if (flag == "--monthly-arrivals") {
            const double count = readProbability();
            if (!(count >= 0 && count <= std::numeric_limits<int>::max() && count == std::floor(count)))
                throw std::invalid_argument("Expected a nonnegative integer arrival count");
            migration.monthlyArrivals = static_cast<int>(count);
        }
        else if (flag == "--emigration-probability") migration.monthlyEmigrationProbability = readProbability();
        else if (flag == "--births") births.enabled = true;
        else if (flag == "--birth-probability") births = {true, readProbability()};
        else if (flag == "--matching-probability" || flag == "--separation-probability" || flag == "--divorce-probability") {
            if (!partnerships) partnerships.emplace();
            const double probability = readProbability();
            if (flag == "--matching-probability") partnerships->matchingProbability = probability;
            else if (flag == "--separation-probability") partnerships->separationProbability = probability;
            else partnerships->divorceProbability = probability;
        }
        else if (flag == "--marriage-probability") marriage = readProbability();
        else if (flag == "--independent-living") moves.enabled = true;
        else if (flag == "--move-out-probability") {
            moves.enabled = true;
            moves.moveOutProbability = readProbability();
        } else if (flag == "--student-multiplier") {
            moves.enabled = true;
            moves.studentMultiplier = readProbability();
        } else if (flag == "--return-probability") {
            moves.enabled = true;
            moves.returnProbability = readProbability();
        } else break;
        ++index;
    }
    const bool custom = argc == index + 2 && std::string_view(argv[index]) == "--output";
    if ((!custom && argc != index) || (healthcare && (migration.monthlyArrivals || migration.monthlyEmigrationProbability || mortality || births.enabled || childcare || moves.enabled || marriage || partnerships.has_value())))
        throw std::invalid_argument("Usage: whatif [--healthcare | [--mortality] [--births] "
                                    "[--matching-probability P] [--separation-probability P] [--divorce-probability P] "
                                    "[--monthly-arrivals N] [--emigration-probability P] [--birth-probability P] [--marriage-probability P] [--childcare] [--independent-living] "
                                    "[--move-out-probability P] [--student-multiplier M] [--return-probability P]] "
                                    "[--output DIR] | --replay SOURCE [DIR]");
    const auto output = custom ? fs::path(argv[index + 1]) : freshPath();
    if (fs::exists(output)) throw std::invalid_argument("Output directory already exists");
    auto experiment = example(healthcare, mortality, births, childcare, moves, marriage, partnerships, migration);
    experiment.run();
    experiment.exportBundle(output);
    if (!custom && !migration.monthlyArrivals && !migration.monthlyEmigrationProbability && !mortality && !births.enabled && !childcare && !moves.enabled && !marriage && !partnerships.has_value()) experiment.exportResults("results");
    std::cout << "Experiment saved in " << output << '\n';
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

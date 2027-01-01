#include "Experiment.hpp"
#include "BuildInfo.hpp"
#include <nlohmann/json.hpp>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>

using nlohmann::json;
namespace fs = std::filesystem;

// One field list drives both directions. Missing fields must never fall back
// to the defaults of a different build.
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PopulationConfig, maxAge, ageWeights, educationWeights,
    initialLaborForceParticipation, participationByAge, initialUnemploymentRate, financialAccountOwnershipRate,
    medianFinancialBalance, savingsLogStdDev, unsecuredDebtRate, medianUnsecuredDebt, debtLogStdDev)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EducationEffects, startingWage, jobFinding, jobLoss)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(LaborTransitions, directHire, startSearch, leave, retire)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EmploymentConfig, transitionsByAge, educationEffects, monthlyJobLossProbability,
    monthlyJobFindingProbability, monthlyStartSearchingProbability, monthlyStopSearchingProbability,
    monthlyQuitAndLeaveProbability, retirementSavingsYears, medianHourlyWage, wageLogStdDev,
    partTimeProbability, fullTimeHours, partTimeHours)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EducationProgram, months, monthlyDropoutProbability, monthlyTuition)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EducationPath, program, probability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EducationConfig, programs, pathways)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FinancialShockConfig, monthlyMedicalProbability, monthlyRepairProbability,
    monthlyOtherProbability, medianMedicalCost, medianRepairCost, medianOtherCost, costLogStdDev)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TaxBracket, lowerBound, rate)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TaxSchedule, standardDeduction, brackets)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TaxConfig, model, single, joint)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PayrollConfig, enabled, socialSecurityRate, wageBase, medicareRate,
    additionalMedicareRate, withholdingThreshold, earningsPerCredit, claimAge, estimatePriorEarnings,
    priorWorkProbability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(HealthcareConfig, model, eligibilityAge, publicShare, wageTaxRate)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PolicyConfig, incomeTaxRate, unemploymentBenefitsEnabled,
    monthlyUnemploymentBenefit, ubiEnabled, monthlyUBI, tax, payroll, healthcare)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(LivingCosts, housing, food, transportation, healthcare,
    studentEducation, monthsPerLivingStandardChange, utilities)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(HouseholdCompositionConfig, partnerEducationMatch, familyEducationMatch,
    partnerWageCorrelation, householdSizeDistribution, householdTypeDistribution, marriageRateByAge,
    childrenDistribution, parentAgeGapDistribution, partnerAgeGapDistribution)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(HouseholdFinanceConfig, childCostFraction, jointDepositFraction,
    jointBalanceFraction, customWeightsBySize, contributionStrategyDistribution,
    sharedExpenseProbabilities, sharedSavingsProbability, sharedDebtProbability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FinancialSupportConfig, supportObligations, voluntarySupportProbability,
    maxSupportFraction, dependentAgeLimit)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(IndependentLivingConfig, enabled, moveOutProbability, studentMultiplier,
    returnProbability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PartnershipConfig, matchingProbability, separationProbability, divorceProbability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(HouseholdConfig, composition, finance, support, independentLiving, monthlyMarriageProbability, partnerships)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MortalityConfig, annualProbability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(BirthConfig, enabled, annualProbability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MigrationConfig, monthlyArrivals, monthlyEmigrationProbability)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ScenarioConfig, migration, births, mortality, population, employment, education, shocks, policy,
    costs, households, useHouseholds, childcare)

namespace {
constexpr int schema = 10;

json buildInfo() {
    return {{"model_version", build_info::model}, {"git_commit", build_info::commit},
            {"source_state", build_info::sourceState}, {"compiler", build_info::compiler},
            {"platform", build_info::platform}, {"rng", "Philox4x32-10/v1"}};
}

void checkFinite(const json& value) {
    if (value.is_number_float() && !std::isfinite(value.get<double>()))
        throw std::invalid_argument("Nonfinite experiment configuration");
    if (value.is_structured())
        for (const auto& child : value) checkFinite(child);
}

void writeFile(const fs::path& path, const std::string& data) {
    std::ofstream out;
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.open(path);
    out << data;
    out.close();
}

template<class T>
T integer(const json& doc, const char* field) {
    const auto& value = doc.at(field);
    if (!value.is_number_unsigned() || value.get<unsigned long long>() > std::numeric_limits<T>::max())
        throw std::invalid_argument(std::string("Invalid ") + field);
    return value.get<T>();
}
}

void Experiment::exportBundle(const fs::path& directory) const {
    if (histories.empty()) throw std::logic_error("Run the experiment before exporting a bundle");
    const json manifest = {{"schema_version", schema}, {"build", buildInfo()},
        {"started_utc", startedUtc}, {"elapsed_seconds", elapsedSeconds}, {"population", populationSize},
        {"seed", seed}, {"months", months}, {"tracked_person", trackedPerson}, {"scenarios", scenarios}};
    // JSON would silently encode a nonfinite value in a disabled module as null.
    checkFinite(manifest);
    const auto data = manifest.dump(2) + "\n";
    if (!fs::create_directories(directory))
        throw std::invalid_argument("Output directory already exists: " + directory.string());
    exportResults(directory);
    if (trackedPerson) {
        fs::create_directory(directory / "people");
        for (const auto& [name, trace] : traces)
            writeFile(directory / "people" / (name + ".csv"), trace);
    }
    // A manifest marks a completed export.
    writeFile(directory / "experiment.json", data);
}

Experiment Experiment::loadBundle(const fs::path& directory) {
    std::ifstream file(directory / "experiment.json");
    if (!file) throw std::invalid_argument("Cannot open experiment.json in " + directory.string());
    auto doc = json::parse(file);
    const int version = integer<int>(doc, "schema_version");
    if (version == 1) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.at("population").emplace("participationByAge", json::array());
    }
    if (version == 1 || version == 2) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.at("employment").emplace("transitionsByAge", json::array());
    }
    if (version >= 1 && version <= 3) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.emplace("mortality", MortalityConfig{});
    }
    if (version >= 1 && version <= 4) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.emplace("births", BirthConfig{});
    }
    if (version >= 1 && version <= 5) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.emplace("childcare", false);
    }
    if (version >= 1 && version <= 6) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.at("households").emplace("independentLiving", IndependentLivingConfig{});
    }
    if (version >= 1 && version <= 7) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.at("households").emplace("monthlyMarriageProbability", 0.0);
    }
    if (version >= 1 && version <= 8) {
        for (auto& scenario : doc.at("scenarios"))
            scenario.at("households").emplace("partnerships", PartnershipConfig{});
    }
    if (version >= 1 && version <= 9) {
        for (auto& scenario : doc.at("scenarios")) scenario.emplace("migration", MigrationConfig{});
    } else if (version != schema)
        throw std::invalid_argument("Unsupported experiment schema version");
    const auto& build = doc.at("build");
    const auto current = buildInfo();
    for (const char* key : {"model_version", "compiler", "platform", "rng"}) {
        if (build.at(key) != current.at(key))
            std::cerr << "Warning: " << key << " differs from original build. Results may differ.\n";
    }
    std::optional<int> track;
    if (!doc.at("tracked_person").is_null()) track = integer<int>(doc, "tracked_person");
    Experiment experiment(integer<int>(doc, "population"), integer<unsigned>(doc, "seed"),
                          integer<int>(doc, "months"), track);
    const auto& inputs = doc.at("scenarios");
    if (!inputs.is_object() || inputs.empty()) throw std::invalid_argument("Missing scenarios");
    for (const auto& [name, input] : inputs.items()) {
        auto config = input.get<ScenarioConfig>();
        // Catch unknown fields, lossy conversions and duplicate map entries.
        if (input != json(config)) throw std::invalid_argument("Invalid scenario encoding: " + name);
        experiment.addScenario(name, std::move(config));
    }
    return experiment;
}

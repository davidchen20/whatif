#include "Experiment.hpp"
#include "Simulation.hpp"
#include "generators/HouseholdGenerator.hpp"
#include "statistics/StatisticsCsv.hpp"
#include <stdexcept>
#include <utility>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace {
void traceHeader(std::ostream& out, bool households) {
    out << std::setprecision(15)
        << "month,age,employment,student,income,taxes,transfers,spending,unexpected_expenses,"
           "debt_payments,savings,debt,net_worth,employee_payroll_tax,social_security_benefit,"
           "public_healthcare,out_of_pocket_healthcare,healthcare_wage_tax";
    if (households) out << ",net_support,housing_contribution,net_joint_transfer";
    out << '\n';
}

void traceMonth(std::ostream& out, const Simulation& sim, int track, bool households) {
    constexpr const char* statuses[] = {"Employed", "Unemployed", "Self-employed", "Retired", "Outside labor force"};
    const auto& p = sim.people().at(track);
    if (p.emigrationMonth && p.emigrationMonth < static_cast<int>(sim.monthlyHistory().size())) return;
    if (!p.alive() && p.deathMonth < static_cast<int>(sim.monthlyHistory().size())) return;
    const auto& e = p.monthlyExpenses;
    out << sim.monthlyHistory().size() << ',' << p.age << ',' << (p.emigrationMonth ? "Emigrated" : p.alive() ? statuses[static_cast<int>(p.employmentStatus)] : "Deceased")
        << ',' << p.isStudent << ',' << p.monthlyIncome.total() << ',' << e.taxes
        << ',' << p.monthlyIncome.governmentTransfers << ',' << e.total() - e.taxes - e.debtPayments
        << ',' << e.unexpected << ',' << e.debtPayments << ',' << p.savings << ',' << p.debt
        << ',' << p.netWorth() << ',' << p.earnings.employeeTax << ',' << p.earnings.monthlyBenefit
        << ',' << p.publicHealthcare << ',' << p.outOfPocketHealthcare << ',' << p.healthcareWageTax;
    if (households)
        out << ',' << p.netSupport << ',' << e.housing << ',' << p.householdTransfer - p.netSupport;
    out << '\n';
}
}

Experiment::Experiment(int populationSize, unsigned int seed, int months, std::optional<int> track)
    : populationSize(populationSize), seed(seed), months(months), trackedPerson(track) {
    if (track && (*track < 0 || *track >= populationSize))
        throw std::invalid_argument("Invalid tracked person");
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
    traces.clear();
}

void Experiment::run(const Observer& observe) {
    if (scenarios.empty()) throw std::logic_error("Add a scenario before running the experiment");
    // Keep monthly summaries only, so each population can be released after its run.
    const auto start = std::chrono::steady_clock::now();
    const auto now = std::time(nullptr);
    std::ostringstream timestamp;
    timestamp << std::put_time(std::gmtime(&now), "%Y-%m-%dT%H:%M:%SZ");
    decltype(histories) completed;
    decltype(traces) tracked;
    for (const auto& [name, config] : scenarios) {
        Simulation sim(config.costs);
        sim.initializePopulation(populationSize, seed, config.population, config.employment,
                                 config.education, config.shocks,
                                 config.useHouseholds ? std::optional{config.households} : std::nullopt, config.mortality,
                                 config.births, config.childcare, config.migration);
        sim.updatePolicy(config.policy);
        std::ostringstream trace;
        if (trackedPerson) traceHeader(trace, config.useHouseholds);
        if (observe) observe(name, sim);
        for (int month = 0; month < months; ++month) {
            sim.step();
            if (observe) observe(name, sim);
            if (trackedPerson) traceMonth(trace, sim, *trackedPerson, config.useHouseholds);
        }
        if (trackedPerson) tracked[name] = trace.str();
        completed.emplace(name, sim.monthlyHistory());
    }
    startedUtc = timestamp.str();
    elapsedSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    histories.swap(completed);
    traces.swap(tracked);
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

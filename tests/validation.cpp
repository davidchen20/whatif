#include "simulation/Experiment.hpp"
#include "simulation/Simulation.hpp"
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {
void rejects(std::string_view field, auto action) {
    try {
        action();
    } catch (const std::invalid_argument& error) {
        if (std::string_view(error.what()).find(field) != std::string_view::npos) return;
        throw;
    }
    throw std::runtime_error("Accepted invalid " + std::string(field));
}

void invalid(std::string_view field, auto change) {
    ScenarioConfig config;
    change(config);
    rejects(field, [&] { config.validate(); });
    Experiment experiment(100, 42, 1);
    rejects("candidate:", [&] { experiment.addScenario("candidate", config); });
}

void settings() {
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr double inf = std::numeric_limits<double>::infinity();
    invalid("participationByAge", [](ScenarioConfig& c) { c.population.participationByAge[25] = 1.1; });
    invalid("totalEntry", [](ScenarioConfig& c) { c.employment.transitionsByAge[16] = {.8, .3}; });
    invalid("retire", [](ScenarioConfig& c) { c.employment.transitionsByAge[65].retire = nan; });
    invalid("ageWeights", [](ScenarioConfig& c) { c.population.ageWeights.fill(0); });
    invalid("educationWeights", [](ScenarioConfig& c) { c.population.educationWeights[0] = nan; });
    invalid("monthlyJobLossProbability", [](ScenarioConfig& c) { c.employment.monthlyJobLossProbability = 1.1; });
    invalid("adjusted", [](ScenarioConfig& c) {
        c.employment.educationEffects[EducationLevel::Bachelor].jobFinding = 5;
    });
    invalid("partTimeHours", [](ScenarioConfig& c) { c.employment.partTimeHours = 41; });
    invalid("living costs", [](ScenarioConfig& c) { c.costs.food[0] = inf; });
    invalid("shock", [](ScenarioConfig& c) { c.shocks.monthlyMedicalProbability = nan; });
    invalid("education", [](ScenarioConfig& c) { c.education.programs.at(EducationLevel::Bachelor).months = 0; });
    invalid("incomeTaxRate", [](ScenarioConfig& c) { c.policy.incomeTaxRate = nan; });
    invalid("monthlyUBI", [](ScenarioConfig& c) { c.policy.monthlyUBI = -1; });
    invalid("monthlyUnemploymentBenefit", [](ScenarioConfig& c) { c.policy.monthlyUnemploymentBenefit = inf; });
    invalid("tax.joint", [](ScenarioConfig& c) {
        c.policy.tax.model = IncomeTaxModel::Federal2026;
        c.policy.tax.joint.brackets[1].lowerBound = 0;
    });
    invalid("tax.single", [](ScenarioConfig& c) {
        c.policy.tax.model = IncomeTaxModel::Federal2026;
        c.policy.tax.single.brackets.back().rate = nan;
    });
    invalid("earningsPerCredit", [](ScenarioConfig& c) {
        c.policy.payroll.enabled = true;
        c.policy.payroll.earningsPerCredit = 0;
    });
    invalid("healthcare", [](ScenarioConfig& c) { c.policy.healthcare.publicShare = -1; });
    invalid("jointDepositFraction", [](ScenarioConfig& c) {
        c.useHouseholds = true;
        c.households.finance.jointDepositFraction = nan;
    });
    invalid("adult payer", [](ScenarioConfig& c) {
        c.useHouseholds = true;
        auto& f = c.households.finance;
        f.contributionStrategyDistribution[HouseholdType::Couple] =
            {{ContributionStrategy::Custom, .01}, {ContributionStrategy::Equal, .99}};
        f.customWeightsBySize[2] = {0, 0};
    });
    invalid("shared expense", [](ScenarioConfig& c) {
        c.useHouseholds = true;
        c.households.finance.sharedExpenseProbabilities[ExpenseCategory::Taxes] = .1;
    });
}

void experiment() {
    rejects("positive", [] { Experiment e(0, 42, 1); });
    rejects("positive", [] { Experiment e(1, 42, 0); });
    Experiment e(3, 42, 1);
    ScenarioConfig c;
    c.policy.incomeTaxRate = 1;
    c.employment.monthlyJobLossProbability = 0;
    c.population.ageWeights = {0, 0, 0, 2}; // Relative weights are valid.
    e.addScenario("baseline", c);
    e.run();
    c.useHouseholds = true;
    c.households.composition.householdSizeDistribution = {{2, 1}};
    rejects("cannot fill", [&] { e.addScenario("pairs", c); });
    if (e.results("baseline").size() != 1) throw std::runtime_error("Lost prior results");
}

void standalone() {
    Simulation sim;
    PopulationConfig adults;
    adults.ageWeights = {0, 0, 0, 1};
    sim.initializePopulation(10, 42, adults);
    PolicyConfig policy;
    policy.ubiEnabled = true;
    policy.monthlyUBI = 100;
    sim.updatePolicy(policy);
    sim.step();
    policy.monthlyUBI = -1;
    rejects("monthlyUBI", [&] { sim.updatePolicy(policy); });
    rejects("duration", [&] { sim.run(-1); });
    EmploymentConfig jobs;
    jobs.monthlyJobFindingProbability = -1;
    rejects("monthlyJobFindingProbability", [&] {
        sim.initializePopulation(5, 7, {}, jobs, {}, {}, HouseholdConfig{});
    });
    sim.step();
    if (sim.monthlyHistory().size() != 2 || sim.getGovernment().ubiExpenditure != 1000)
        throw std::runtime_error("Rejected configuration changed simulation state");
}
}

int main() {
    settings();
    experiment();
    standalone();
}

#include "simulation/Simulation.hpp"
#include "statistics/StatisticsSystem.hpp"
#include "simulation/Experiment.hpp"
#include "systems/HouseholdSystem.hpp"
#include <cmath>
#include <stdexcept>
#include <string>

void near(double actual, double expected) {
    if (!(std::abs(actual - expected) < 1e-5))
        throw std::runtime_error(std::to_string(actual) + " expected " + std::to_string(expected));
}

struct Example {
    LivingCosts costs;
    std::vector<Person> people;
    std::vector<Household> homes{Household{}};
    std::vector<Relationship> links;
    HouseholdConfig config;
    MonthlyFlows flows;
    KeyedRandom rng{42, 1};

    explicit Example(int n = 2) : people(n) {
        costs.housing.fill(1000);
        costs.food.fill(0);
        costs.healthcare.fill(0);
        costs.transportation.fill(0);
        for (int i = 0; i < n; ++i) {
            people[i].id = i;
            people[i].behavioralCharacteristics.propensityToConsume = 0;
            homes[0].memberIds.push_back(i);
        }
        if (n > 1) homes[0].sharedExpenses.emplace_back().participantIds = homes[0].memberIds;
    }
    void step() {
        flows = {};
        HouseholdSystem::settleMonth(people, homes, links, config, costs, {}, flows, rng);
    }
};

void splits() {
    Example e(3);
    auto& bill = e.homes[0].sharedExpenses[0];
    bill.participantIds = {0, 1};
    bill.fixedAmount = 2400;
    bill.contributionStrategy = ContributionStrategy::ProportionalToIncome;
    e.people[0].monthlyIncome.wages = 7000;
    e.people[0].monthlyExpenses.taxes = 1000;
    e.people[1].monthlyIncome.wages = 2000;
    e.step();
    near(e.people[0].monthlyExpenses.housing, 1800);
    near(e.people[1].monthlyExpenses.housing, 600);
    near(e.flows.purchasesReceived, 3400);
    bill.contributionStrategy = ContributionStrategy::Custom;
    bill.customWeights = {1, 2};
    e.step();
    near(e.people[0].monthlyExpenses.housing, 800);
    bill.contributionStrategy = ContributionStrategy::SingleProvider;
    bill.providerId = 1;
    e.step();
    near(e.people[1].monthlyExpenses.housing, 2400);
    bill.providerId = 2;
    try { e.step(); } catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("Nonparticipant provider accepted");
}

void support() {
    Example e;
    e.people[0].monthlyIncome.wages = 1500;
    e.links.push_back({0,1,RelationshipType::Roommate,SupportObligation::Voluntary});
    e.config.support.voluntarySupportProbability = 1;
    e.step();
    near(e.people[0].savings, 750);
    near(e.people[1].debt, 250);
    near(e.flows.incomePaid, 1500);
    near(e.flows.purchasesReceived, 1000);

    Example family;
    family.people[1].age = 8;
    family.costs.food.fill(200);
    family.links.push_back({0,1,RelationshipType::Parent,SupportObligation::Mandatory});
    family.step();
    near(family.people[0].debt, 1300);
    near(family.people[1].debt, 0);
    near(family.flows.loansIssued, 1300);
    near(family.flows.purchasesReceived, 1300);
}

void metrics() {
    Example e;
    e.people[0].monthlyIncome.wages = 1000;
    e.links.push_back({0, 1, RelationshipType::Spouse, SupportObligation::Mandatory});
    e.homes[0].sharedSavingsEnabled = e.homes[0].sharedDebtEnabled = true;
    e.homes[0].sharedSavings = 200;
    e.homes[0].sharedDebt = 50;
    e.step();
    auto s = StatisticsSystem::collect(e.people, {}, e.flows, 1, e.homes);
    near(s.households, 1);
    near(s.meanHouseholdSize, 2);
    near(s.adultEssentialsShortfallRate, .5);
    near(s.adultShortfallAfterSupportRate, 0);
    near(s.householdEssentialsShortfallRate, 0);
    near(s.medianHouseholdNetWorth, 150);
    near(s.housingCostsAvoided, 1000);
    near(s.supportPaid, 500);
    near(s.jointSavings, 200);
    near(s.jointDebt, 50);
    e.people[0].monthlyIncome.wages = 800;
    e.step();
    s = StatisticsSystem::collect(e.people, {}, e.flows, 2, e.homes);
    near(s.householdEssentialsShortfallRate, 1);
    near(s.adultShortfallAfterSupportRate, .5);
    near(s.supportPaid, 300);
    near(s.jointSavings, 0);
}

void accounts() {
    Example e;
    auto& h = e.homes[0];
    h.sharedDebtEnabled = h.sharedSavingsEnabled = true;
    h.sharedSavings = 400;
    e.step();
    near(h.sharedSavings, 0);
    near(h.sharedDebt, 600);
    near(e.flows.loansIssued, 600);
    for (auto& p : e.people) {
        near(p.debt, 0);
        p.monthlyIncome.wages = 1500;
    }
    e.config.finance.jointDepositFraction = .5;
    e.step();
    near(e.flows.loanRepayments, 600);
    near(e.people[0].monthlyExpenses.debtPayments, 300);
    near(e.people[1].monthlyExpenses.debtPayments, 300);
    near(h.sharedDebt, 0);
    near(h.sharedSavings, 700);
    near(e.people[0].savings + e.people[1].savings, 700);
}

void single() {
    Example e(1);
    e.people[0].monthlyIncome.wages = 2000;
    e.people[0].debt = 500;
    auto individual = e.people.front();
    MonthlyFlows flows;
    settleConsumption(individual, e.costs, flows);
    e.step();
    near(e.people[0].netWorth(), individual.netWorth());
    near(e.flows.externalCashChange(), flows.externalCashChange());
}

void conservation() {
    Simulation sim;
    sim.initializePopulation(300, 42, {}, {}, {}, {}, HouseholdConfig{});
    double cash = 0, debt = 0;
    for (const auto& p : sim.people()) { cash += p.savings; debt += p.debt; }
    for (const auto& h : sim.households()) { cash += h.sharedSavings; debt += h.sharedDebt; }
    near(sim.collectStatistics().totalSavings, cash);
    for (int month = 0; month < 120; ++month) {
        sim.step();
        auto& flows = sim.monthlyFlows();
        cash -= flows.externalCashChange();
        debt += flows.loansIssued - flows.loanRepayments;
        auto& s = sim.monthlyHistory().back();
        near(s.totalSavings + sim.getGovernment().treasury, cash);
        near(s.totalDebt, debt);
    }
    sim.initializePopulation(10, 42);
    near(sim.households().size(), 0);
    near(sim.relationships().size(), 0);

    ScenarioConfig scenario;
    scenario.useHouseholds = true;
    scenario.households.composition.householdTypeDistribution = {{HouseholdType::Couple, 1}};
    scenario.households.composition.householdSizeDistribution = {{2, 1}};
    scenario.households.finance.contributionStrategyDistribution[HouseholdType::Couple] =
        {{ContributionStrategy::Custom, 1}};
    scenario.households.finance.customWeightsBySize[2] = {1, 3};
    sim.initializePopulation(300, 42, {}, {}, {}, {}, scenario.households);
    sim.step();
    near(sim.people()[1].monthlyExpenses.housing, 3 * sim.people()[0].monthlyExpenses.housing);
    Experiment experiment(300, 42, 2);
    experiment.addScenario("a", scenario);
    experiment.addScenario("b", scenario);
    experiment.run();
    near(experiment.results("a").front().totalSavings, sim.monthlyHistory().front().totalSavings);
    near(experiment.results("a").back().totalSavings, experiment.results("b").back().totalSavings);
}
int main() {
    splits();
    support();
    metrics();
    accounts();
    single();
    conservation();
}

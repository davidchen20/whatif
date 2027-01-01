#include "simulation/Simulation.hpp"
#include "systems/FinancialShockSystem.hpp"
#include <limits>
#include <stdexcept>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void testSettlement() {
    FinancialShockConfig shocks{1, 1, 1};
    shocks.costLogStdDev = 0;
    KeyedRandom rng{42, 1};
    Person p;
    p.monthlyIncome.wages = 4000;
    p.monthlyExpenses.taxes = 1000;
    p.savings = 1000;
    p.debt = 500;
    MonthlyFlows flows;
    FinancialShockSystem::applyShocks(p, shocks, rng);
    settleConsumption(p, {}, flows);
    check(p.monthlyExpenses.unexpected == 3500, "Multiple shocks should add up");
    check(p.monthlyExpenses.debtPayments == 0 && p.monthlyExpenses.discretionary == 0,
          "Shocks should take priority over repayment and discretionary spending");
    check(p.savings == 0 && p.debt == 2300, "Incorrect shock financing");
    check(flows.loansIssued == 1800 && flows.purchasesReceived == 5800, "Incorrect lender or seller flows");

    FinancialShockSystem::applyShocks(p, {0, 0, 0}, rng);
    flows = {};
    settleConsumption(p, {}, flows);
    check(p.monthlyExpenses.unexpected == 0 && p.monthlyExpenses.debtPayments == 280,
          "Shock persisted into next month");
    p.age = 17;
    FinancialShockSystem::applyShocks(p, shocks, rng);
    check(p.monthlyExpenses.unexpected == 0, "Shock charged to minor");
}

void testSimulation() {
    PopulationConfig adults;
    adults.ageWeights = {0, 0, 0, 1};
    EmploymentConfig jobs;
    jobs.retirementSavingsYears = 0;
    FinancialShockConfig repair{0, 1, 0};
    Simulation sim;
    auto run = [&](FinancialShockConfig config) {
        sim.initializePopulation(80, 42, adults, jobs, {}, config);
        sim.run(6);
        return sim.people();
    };
    const auto first = run(repair);
    const auto replay = run(repair);
    const auto none = run({0, 0, 0});
    double total = 0;
    for (std::size_t i = 0; i < first.size(); ++i) {
        const double amount = first[i].monthlyExpenses.unexpected;
        check(amount > 0 && amount == replay[i].monthlyExpenses.unexpected, "Shock seed mismatch");
        check(none[i].monthlyExpenses.unexpected == 0, "Disabled shocks still charged");
        check(first[i].employmentStatus == none[i].employmentStatus &&
              first[i].hourlyWage == none[i].hourlyWage, "Shock draws affected employment RNG");
        total += amount;
    }
    check(total > 0 && first[0].monthlyExpenses.unexpected != first[1].monthlyExpenses.unexpected,
          "Expected variable costs");
    repair.costLogStdDev = 0;
    run(repair);
    check(sim.collectStatistics().unexpectedExpenses == 80000, "Incorrect monthly shock total");
}

void expectInvalid(FinancialShockConfig config) {
    try {
        Simulation sim;
        sim.initializePopulation(1, 42, {}, {}, {}, config);
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Invalid shock configuration accepted");
}
}

int main() {
    testSettlement();
    testSimulation();
    expectInvalid({.monthlyRepairProbability = 1.1});
    expectInvalid({.medianMedicalCost = -1});
    expectInvalid({.costLogStdDev = std::numeric_limits<double>::quiet_NaN()});
}

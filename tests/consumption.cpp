#include "simulation/Simulation.hpp"
#include <cmath>
#include <stdexcept>

void check(double actual, double expected) {
    if (!(std::abs(actual - expected) < 1e-6))
        throw std::runtime_error("Unexpected monthly balance");
}

int main() {
    Person p;
    MonthlyFlows flows;
    p.monthlyIncome.wages = 2500;
    p.monthlyExpenses.taxes = 500;
    p.behavioralCharacteristics.propensityToConsume = 0.5;
    settleConsumption(p, {}, flows);
    check(p.monthlyExpenses.discretionary, 275);
    check(p.savings, 275);
    check(flows.purchasesReceived, 1725);
    check(flows.externalCashChange(), -275);

    p.monthlyIncome = {};
    p.monthlyExpenses.taxes = 0;
    flows = {};
    settleConsumption(p, {}, flows);
    check(p.monthlyExpenses.discretionary, 0);
    check(p.savings, 0);
    check(p.debt, 1175);
    check(flows.loansIssued, 1175);
    check(flows.externalCashChange(), 275);

    p = {};
    p.age = 12;
    settleConsumption(p, {}, flows);
    check(p.debt, 0);
    check(p.monthlyExpenses.total(), 0);

    LivingCosts costs;
    costs.housing = 400;
    Simulation sim(costs);
    sim.initializePopulation(1000, 42);
    for (int month = 0; month < 13; ++month) {
        double savings = 0, debt = 0;
        for (const auto& person : sim.people()) {
            savings += person.savings;
            debt += person.debt;
        }
        sim.step();
        for (const auto& person : sim.people()) {
            savings -= person.savings;
            debt -= person.debt;
        }
        check(sim.monthlyFlows().externalCashChange(), savings);
        check(sim.monthlyFlows().loansIssued, -debt);
    }
    sim.initializePopulation(1000, 42);
    check(sim.monthlyFlows().purchasesReceived, 0);
    costs.food = -1;
    try {
        Simulation invalid(costs);
    } catch (const std::invalid_argument&) {
        return 0;
    }
    throw std::runtime_error("Negative food cost accepted");
}

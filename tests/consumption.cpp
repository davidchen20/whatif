#include "simulation/Simulation.hpp"
#include <cmath>
#include <stdexcept>

void check(double actual, double expected) {
    if (!(std::abs(actual - expected) < 1e-6))
        throw std::runtime_error("Unexpected monthly balance");
}

void testRepayment() {
    Person borrower;
    borrower.debt = 1500;
    borrower.monthlyIncome.wages = 4000;
    borrower.monthlyExpenses.taxes = 800;
    borrower.behavioralCharacteristics.propensityToRepayDebt = 0.4;
    borrower.behavioralCharacteristics.propensityToConsume = 0.5;
    MonthlyFlows flows;
    // Same $1750 surplus each month until the last $100 of principal is paid.
    for (double payment : {700., 700., 100., 0.}) {
        flows = {};
        const double openingDebt = borrower.debt;
        const double openingSavings = borrower.savings;
        settleConsumption(borrower, {}, flows);
        if (borrower.monthlyExpenses.debtPayments != payment)
            throw std::runtime_error("Repayment should use only this month's surplus and remaining debt");
        check(borrower.debt, openingDebt - payment);
        check(flows.loanRepayments, payment);
        check(flows.loansIssued, 0);
        check(borrower.monthlyExpenses.discretionary, (1750 - payment) / 2);
        check(borrower.savings - openingSavings, (1750 - payment) / 2);
    }
    borrower.debt = 500;
    borrower.monthlyIncome.wages = 0;
    borrower.monthlyExpenses.taxes = 0;
    flows = {};
    settleConsumption(borrower, {}, flows);
    check(flows.loanRepayments, 0);
    check(borrower.debt, 500);
}

int main() {
    testRepayment();
    Person p;
    MonthlyFlows flows;
    p.monthlyIncome.wages = 2500;
    p.monthlyExpenses.taxes = 500;
    p.behavioralCharacteristics.propensityToConsume = 0.5;
    settleConsumption(p, {}, flows);
    check(p.monthlyExpenses.discretionary, 275);
    check(p.savings, 275);
    check(flows.purchasesReceived, 1725);
    check(flows.externalCashChange(), -775);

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
        const auto before = sim.getGovernment();
        if (month == 1) {
            PolicyConfig policy;
            policy.ubiEnabled = true;
            policy.monthlyUBI = 2000;
            policy.incomeTaxRate = 0;
            sim.updatePolicy(policy);
        }
        sim.step();
        const auto& after = sim.getGovernment();
        double taxes = 0, transfers = 0;
        for (const auto& person : sim.people()) {
            savings -= person.savings;
            debt -= person.debt;
            taxes += person.monthlyExpenses.taxes;
            transfers += person.monthlyIncome.governmentTransfers;
        }
        check(after.totalRevenue(), taxes);
        check(after.totalExpenditure(), transfers);
        check(sim.monthlyFlows().governmentLoansIssued, after.debt - before.debt);
        check(sim.monthlyFlows().externalCashChange() + after.treasury - before.treasury, savings);
        check(sim.monthlyFlows().loansIssued - sim.monthlyFlows().loanRepayments, -debt);
    }
    sim.initializePopulation(1000, 42);
    check(sim.monthlyFlows().purchasesReceived, 0);
    check(sim.getGovernment().debt, 0);

    // One adult, no wages or benefits other than UBI. The lender funds the entire transfer.
    PopulationConfig adults;
    adults.ageWeights = {0, 0, 0, 1};
    adults.initialLaborForceParticipation = 0;
    EmploymentConfig jobs;
    jobs.monthlyStartSearchingProbability = 0;
    sim.initializePopulation(1, 42, adults, jobs);
    const double opening = sim.people()[0].savings;
    sim.step();
    check(sim.monthlyFlows().incomePaid, 0);
    check(sim.monthlyFlows().governmentLoansIssued, 2000);
    check(sim.getGovernment().debt, 2000);
    check(sim.people()[0].savings - opening + sim.monthlyFlows().externalCashChange(), 0);
    costs.food = -1;
    try {
        Simulation invalid(costs);
    } catch (const std::invalid_argument&) {
        return 0;
    }
    throw std::runtime_error("Negative food cost accepted");
}

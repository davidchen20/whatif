#include "simulation/Simulation.hpp"
#include <cmath>
#include <stdexcept>

void check(double actual, double expected) {
    if (!(std::abs(actual - expected) < 1e-6))
        throw std::runtime_error("Unexpected monthly balance");
}

void testBrackets() {
    LivingCosts costs;
    auto verify = [&](IncomeBracket bracket, double total) {
        Person adult;
        adult.livingStandard = adult.incomeBracket = bracket;
        MonthlyFlows flows;
        settleConsumption(adult, costs, flows);
        check(adult.monthlyExpenses.total(), total);
        check(flows.purchasesReceived, total);
        check(adult.debt, total);
    };
    verify(IncomeBracket::LowIncome, 1150);
    verify(IncomeBracket::MiddleIncome, 2300);
    verify(IncomeBracket::HighIncome, 4800);
    costs.housing[2] = 3100;
    verify(IncomeBracket::HighIncome, 4900);
    try {
        costs.essentials(static_cast<IncomeBracket>(3));
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Invalid bracket accepted");
}

void testRepayment(const LivingCosts& costs) {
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
        settleConsumption(borrower, costs, flows);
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
    settleConsumption(borrower, costs, flows);
    check(flows.loanRepayments, 0);
    check(borrower.debt, 500);
}

void testLivingStandards() {
    using B = IncomeBracket;
    PopulationConfig adults;
    adults.ageWeights = {0, 0, 0, 1};
    adults.initialLaborForceParticipation = 1;
    adults.initialUnemploymentRate = 0;
    EmploymentConfig jobs;
    jobs.retirementSavingsYears = 0;
    jobs.monthlyJobLossProbability = 1;
    jobs.monthlyJobFindingProbability = 0;
    jobs.monthlyQuitAndLeaveProbability = 0;
    Simulation sim;
    sim.initializePopulation(30, 42, adults, jobs);
    int high = 0;
    for (const auto& p : sim.people()) {
        if (p.livingStandard == B::HighIncome) ++high;
        if (p.livingStandard != p.incomeBracket) throw std::runtime_error("Wrong initial lifestyle");
    }
    check(high, 10);
    for (int month = 1; month <= 6; ++month) {
        sim.step();
        int highCosts = 0, middleCosts = 0;
        for (const auto& p : sim.people()) {
            if (p.incomeBracket != B::LowIncome) throw std::runtime_error("Stale bracket after layoff");
            highCosts += p.monthlyExpenses.housing == 3000;
            middleCosts += p.monthlyExpenses.housing == 1400;
        }
        check(highCosts, month < 3 ? 10 : 0);
        check(middleCosts, month < 6 ? 10 : 0);
    }

    LivingCosts costs;
    costs.monthsPerLivingStandardChange = 2;
    MonthlyFlows flows;
    Person p;
    p.incomeBracket = B::HighIncome;
    settleConsumption(p, costs, flows);
    p.incomeBracket = B::LowIncome;
    settleConsumption(p, costs, flows);
    p.incomeBracket = B::HighIncome;
    settleConsumption(p, costs, flows);
    check(p.monthlyExpenses.housing, 1400);
    settleConsumption(p, costs, flows);
    check(p.monthlyExpenses.housing, 3000);
}

int main() {
    testLivingStandards();
    testBrackets();
    LivingCosts costs;
    costs.housing[1] = 550; // $1450 essentials for the accounting examples.
    testRepayment(costs);
    Person p;
    MonthlyFlows flows;
    p.monthlyIncome.wages = 2500;
    p.monthlyExpenses.taxes = 500;
    p.behavioralCharacteristics.propensityToConsume = 0.5;
    settleConsumption(p, costs, flows);
    check(p.monthlyExpenses.discretionary, 275);
    check(p.savings, 275);
    check(flows.purchasesReceived, 1725);
    check(flows.externalCashChange(), -775);

    p.monthlyIncome = {};
    p.monthlyExpenses.taxes = 0;
    flows = {};
    settleConsumption(p, costs, flows);
    check(p.monthlyExpenses.discretionary, 0);
    check(p.savings, 0);
    check(p.debt, 1175);
    check(flows.loansIssued, 1175);
    check(flows.externalCashChange(), 275);

    p = {};
    p.age = 12;
    settleConsumption(p, costs, flows);
    check(p.debt, 0);
    check(p.monthlyExpenses.total(), 0);

    costs.housing[1] = 400;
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
    costs.food[0] = -1; // Validate inactive brackets too.
    try {
        Simulation invalid(costs);
    } catch (const std::invalid_argument&) {
        return 0;
    }
    throw std::runtime_error("Negative food cost accepted");
}

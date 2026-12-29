#include "simulation/Simulation.hpp"
#include "systems/FiscalSystem.hpp"
#include "systems/SocialSecuritySystem.hpp"
#include "systems/TaxSystem.hpp"
#include <cmath>
#include <stdexcept>
#include <string>

void near(double a, double b) {
    if (!(std::abs(a-b) < 1e-5))
        throw std::runtime_error(std::to_string(a) + " expected " + std::to_string(b));
}

int main() {
    PolicyConfig policy;
    policy.payroll.enabled = true;
    policy.incomeTaxRate = 0;
    auto taxes = TaxSystem::payrollTaxes(20000, 184000, policy.payroll);
    near(taxes.socialSecurity, 31);
    near(taxes.medicare, 290);
    near(taxes.additionalMedicare, 36);
    near(taxes.employee(), 357);
    near(taxes.employer(), 321);
    EarningsRecord history;
    history.highestYears.assign(35, 60000);
    history.credits = 39;
    near(SocialSecuritySystem::retirementBenefit(history), 0);
    history.credits = 40;
    near(SocialSecuritySystem::retirementBenefit(history), 2345);
    history.highestYears.assign(35, 120000);
    near(SocialSecuritySystem::retirementBenefit(history), 3563);

    std::vector<Person> people(1);
    auto& p = people.front();
    p.age = 66;
    p.earnings = history;
    p.monthlyIncome.wages = 5000;
    Government g;
    FiscalSystem::applyPolicies(people, {}, g, policy, 1);
    near(g.totalRevenue(), 765);
    near(p.monthlyExpenses.taxes, 382.50);
    near(g.employerPayroll, 382.50);
    near(g.totalExpenditure(), 0);
    near(p.earnings.credits, 42);
    p.age = 67;
    p.earnings.yearWages = 220000;
    FiscalSystem::beginMonth(g);
    FiscalSystem::applyPolicies(people, {}, g, policy, 1);
    near(g.totalRevenue(), 765);
    near(g.beneficiaries, 1);
    near(g.socialSecurityExpenditure, 3563);
    near(p.monthlyIncome.governmentTransfers, 3563);
    FiscalSystem::beginMonth(g);
    FiscalSystem::applyPolicies(people, {}, g, policy, 2);
    near(p.earnings.credits, 46);
    near(g.totalExpenditure(), 3563);

    Simulation sim;
    policy.tax.model = IncomeTaxModel::Federal2026;
    sim.updatePolicy(policy);
    sim.initializePopulation(300, 42, {}, {}, {}, {}, HouseholdConfig{});
    double cash = sim.collectStatistics().totalSavings;
    for (int m = 0; m < 25; ++m) {
        sim.step();
        const auto& s = sim.monthlyHistory().back();
        double paid = 0, benefits = 0;
        for (const auto& person : sim.people()) {
            paid += person.monthlyExpenses.taxes;
            benefits += person.earnings.monthlyBenefit;
        }
        near(paid + s.employerPayroll, s.taxRevenue);
        near(benefits, s.socialSecurityExpenditure);
        cash -= sim.monthlyFlows().externalCashChange();
        near(cash, s.totalSavings + sim.getGovernment().treasury);
    }
    auto original = sim.monthlyHistory().front();
    if (!original.beneficiaries) throw std::runtime_error("Missing prior histories");
    sim.initializePopulation(300, 42, {}, {}, {}, {}, HouseholdConfig{});
    sim.step();
    near(sim.monthlyHistory().front().socialSecurityExpenditure, original.socialSecurityExpenditure);
}

#include <string>
#include "systems/FiscalSystem.hpp"
#include "systems/TaxSystem.hpp"
#include "simulation/Simulation.hpp"
#include <cmath>
#include <stdexcept>

void near(double actual, double expected) {
    if (!(std::abs(actual - expected) < 1e-6)) throw std::runtime_error(std::to_string(actual) + " expected " + std::to_string(expected));
}

int main() {
    PolicyConfig policy;
    using F = FilingStatus;
    near(TaxSystem::calculateTaxes(60000, F::Single, policy).incomeTax, 12000);
    policy.tax.model = IncomeTaxModel::Federal2026;
    auto verify = [&](F status, double deduction, const std::array<double, 7>& limits,
                      const std::array<double, 7>& taxes) {
        constexpr double rates[] = {.10, .12, .22, .24, .32, .35, .37};
        near(TaxSystem::calculateTaxes(deduction - 1, status, policy).incomeTax, 0);
        for (int i = 0; i < 7; ++i) {
            const double gross = limits[i] + deduction;
            near(TaxSystem::calculateTaxes(gross, status, policy).incomeTax, taxes[i]);
            auto result = TaxSystem::calculateTaxes(gross + 1, status, policy);
            near(result.incomeTax, taxes[i] + rates[i]);
            near(result.marginalRate, rates[i]);
            near(result.effectiveRate, result.incomeTax / (gross + 1));
        }
    };
    verify(F::Single, 16100, {0,12400,50400,105700,201775,256225,640600},
           {0,1240,5800,17966,41024,58448,192979.25});
    verify(F::MarriedJoint, 32200, {0,24800,100800,211400,403550,512450,768700},
           {0,2480,11600,35932,82048,116896,206583.50});

    Government government;
    std::vector<Person> people(2);
    std::vector<Relationship> links{{0,1,RelationshipType::Spouse},{1,0,RelationshipType::Spouse}};
    people[0].monthlyIncome.wages = 133000;
    policy.ubiEnabled = true;
    policy.monthlyUBI = 1000;
    bool refunded = false;
    double total = 0;
    for (int month = 1; month <= 12; ++month) {
        FiscalSystem::beginMonth(government);
        FiscalSystem::applyPolicies(people, links, government, policy, month);
        near(people[0].monthlyExpenses.taxes, government.incomeTaxRevenue);
        near(people[1].monthlyExpenses.taxes, 0);
        near(government.ubiExpenditure, 2000);
        total += government.incomeTaxRevenue;
        refunded |= government.incomeTaxRevenue < 0;
        people[0].monthlyIncome.wages = 0;
    }
    near(total, 11600);
    if (!refunded) throw std::runtime_error("Missing withholding refund");
    people[0].employmentStatus = EmploymentStatus::Unemployed;
    people[0].monthlyIncome.investmentIncome = 4000;
    FiscalSystem::beginMonth(government);
    FiscalSystem::applyPolicies(people, {}, government, policy, 1);
    near(government.incomeTaxRevenue, 5020. / 12);
    near(people[0].monthlyIncome.governmentTransfers, 2000);

    Simulation sim;
    sim.initializePopulation(100, 42, {}, {}, {}, {}, HouseholdConfig{});
    sim.updatePolicy(policy);
    for (int month = 0; month < 24; ++month) {
        sim.step();
        double paid = 0;
        for (const auto& p : sim.people()) paid += p.monthlyExpenses.taxes;
        near(paid, sim.monthlyHistory().back().taxRevenue);
    }
}

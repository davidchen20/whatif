#include "simulation/Simulation.hpp"
#include "systems/HealthcareSystem.hpp"
#include "systems/FinancialShockSystem.hpp"
#include "systems/HouseholdSystem.hpp"
#include <cmath>
#include <stdexcept>

void near(double a, double b) {
    if (!(std::abs(a - b) < 1e-5)) throw std::runtime_error("Incorrect healthcare balance");
}

int main() {
    HealthcareConfig care{HealthcareModel::Medicare, 65, .80};
    FinancialShockConfig shocks;
    shocks.costLogStdDev = 0;
    shocks.monthlyMedicalProbability = shocks.monthlyRepairProbability = 1;
    shocks.monthlyOtherProbability = 0;
    KeyedRandom rng{42, 1};
    Person p;
    for (int age : {64, 65}) {
        p.age = age;
        MonthlyFlows flows;
        FinancialShockSystem::applyShocks(p, shocks, rng);
        p.monthlyExpenses.healthcare = 100;
        HealthcareSystem::apply(p, care, flows);
        near(flows.coveredPeople, age == 65);
        near(flows.publicHealthcare, age == 65 ? 1680 : 0);
        near(flows.outOfPocketHealthcare + flows.publicHealthcare, 2100);
        near(p.monthlyExpenses.unexpected, age == 65 ? 1400 : 3000);
    }
    std::vector<Person> people(2);
    people[0].id = 0;
    people[1].id = 1;
    people[1].age = 7;
    std::vector<Household> homes(1);
    homes[0].memberIds = {0, 1};
    auto& bill = homes[0].sharedExpenses.emplace_back();
    bill.category = ExpenseCategory::Healthcare;
    bill.participantIds = {0, 1};
    MonthlyFlows flows;
    care.model = HealthcareModel::Universal;
    HouseholdSystem::settleMonth(people, homes, {{0,1,RelationshipType::Parent,SupportObligation::Mandatory}},
                                 {}, {}, {}, flows, rng, care);
    near(flows.coveredPeople, 2);
    near(flows.publicHealthcare, 160);
    near(bill.amount, 40);
    near(people[1].publicHealthcare, 40);

    for (bool households : {false, true}) {
        Simulation sim;
        PolicyConfig policy;
        policy.healthcare = {HealthcareModel::Universal, 65, 1., .03};
        policy.payroll.enabled = households;
        sim.updatePolicy(policy);
        sim.initializePopulation(200, 42, {}, {}, {}, shocks,
                                 households ? std::optional{HouseholdConfig{}} : std::nullopt);
        double cash = sim.collectStatistics().totalSavings;
        for (int m = 0; m < 15; ++m) {
            sim.step();
            const auto& s = sim.monthlyHistory().back();
            near(s.coveredPeople, 200);
            near(s.outOfPocketHealthcare, 0);
            near(s.healthcareExpenditure, sim.monthlyFlows().publicHealthcare);
            double wages = 0;
            for (const auto& person : sim.people()) wages += person.monthlyIncome.wages;
            near(s.healthcareWageTax, .03 * wages);
            near(s.taxRevenue, s.incomeTaxRevenue + s.medicareRevenue + s.socialSecurityRevenue + s.healthcareWageTax);
            near(s.governmentExpenditure, s.healthcareExpenditure + s.unemploymentExpenditure + s.socialSecurityExpenditure);
            cash -= sim.monthlyFlows().externalCashChange();
            near(cash, s.totalSavings + sim.getGovernment().treasury);
        }
    }
    care.publicShare = 1.1;
    try { care.validate(); } catch (const std::invalid_argument&) { return 0; }
    throw std::runtime_error("Invalid share accepted");
}

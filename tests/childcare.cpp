#include "simulation/Simulation.hpp"
#include "systems/HouseholdSystem.hpp"
#include <cmath>
#include <stdexcept>

namespace {
void near(double actual, double expected, const char* message) {
    if (!(std::abs(actual - expected) < 1e-5)) throw std::runtime_error(message);
}

MonthlyFlows family(std::vector<double> wages, std::vector<int> ages, bool enabled = true) {
    std::vector<Person> people(wages.size() + ages.size());
    std::vector<Household> homes(1);
    std::vector<Relationship> links;
    auto& home = homes.front();
    for (int i = 0; i < static_cast<int>(people.size()); ++i) {
        auto& person = people[i];
        person.id = i;
        home.memberIds.push_back(i);
        person.behavioralCharacteristics.propensityToConsume = 0;
        if (i < static_cast<int>(wages.size())) {
            person.age = 35;
            person.monthlyIncome.wages = wages[i];
        } else {
            person.age = ages[i - wages.size()];
            person.publicCare = wages.empty();
            for (int j = 0; j < static_cast<int>(wages.size()); ++j)
                links.push_back({j,i,RelationshipType::Parent,SupportObligation::Mandatory});
        }
    }
    if (!wages.empty()) {
        for (auto category : {ExpenseCategory::Housing, ExpenseCategory::Education}) {
            auto& bill = home.sharedExpenses.emplace_back();
            bill.category = category;
            bill.participantIds = home.memberIds;
        }
    }
    MonthlyFlows flows;
    flows.childcareEnabled = enabled;
    HouseholdSystem::settleMonth(people, homes, links, {}, {}, {}, flows, KeyedRandom(42,1));
    if (!wages.empty()) {
        near(home.sharedExpenses[0].amount, 1400, "Housing charged twice");
        near(home.sharedExpenses[1].amount, 0, "School charged as tuition");
    }
    for (const auto& person : people)
        if (person.age < 18) near(person.debt, 0, "Child acquired debt");
    return flows;
}
}

int main() {
    for (auto wages : {std::vector<double>{4000}, {4000,0}, {2000,2000}}) {
        auto base = family(wages, {0,5,13}, false);
        auto care = family(wages, {0,5,13});
        near(base.childcareSubsidy, 0, "Disabled subsidy");
        near(care.childcare, 1300, "Childcare gross");
        near(care.schoolExpenses, 200, "School gross");
        near(care.otherCare, 190, "Other care gross");
        near(care.childcareSubsidy, 650, "Subsidy threshold");
        near(care.supportPaid - base.supportPaid, 1040, "Support duplicated");
        near(care.purchasesReceived - base.purchasesReceived, 1040, "Net purchases");
    }
    auto above = family({2000,2001}, {2,3,4,12,17,18});
    near(above.childcareSubsidy, 0, "Combined income");
    near(above.childcare, 2800, "Age limits");
    near(above.schoolExpenses, 200, "School age limits");
    near(above.otherCare, 340, "Other age limits");
    auto orphan = family({}, {1});
    near(orphan.childcareSubsidy, 0, "Overlapping subsidy");
    near(orphan.publicCare, 1325, "Public care includes ordinary necessities");

    Simulation sim;
    sim.initializePopulation(500, 42, {}, {}, {}, {}, HouseholdConfig{}, {}, {true,.6}, true);
    double cash = sim.collectStatistics().totalSavings;
    double subsidies = 0;
    for (int month = 0; month < 24; ++month) {
        sim.step();
        const auto& s = sim.monthlyHistory().back();
        const auto& flows = sim.monthlyFlows();
        cash -= flows.externalCashChange();
        near(s.totalSavings + sim.getGovernment().treasury, cash, "Cash conservation");
        near(s.governmentExpenditure, s.unemploymentExpenditure + s.childcareSubsidy, "Government expense");
        subsidies += s.childcareSubsidy;
        for (const auto& p : sim.people())
            if (p.birthMonth == month + 1 && p.monthlyExpenses.dependentCare < 600)
                throw std::runtime_error("Birth-month care missing");
    }
    if (subsidies <= 0) throw std::runtime_error("Expected subsidies");
}

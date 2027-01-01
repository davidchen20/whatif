#include <algorithm>
#include "generators/HouseholdGenerator.hpp"
#include <cmath>
#include <set>
#include <stdexcept>
#include <tuple>

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int main() {
    using R = RelationshipType;
    using H = HouseholdType;
    ScenarioConfig config;
    auto& p = config.population;
    p.financialAccountOwnershipRate = p.unsecuredDebtRate = 1;
    p.savingsLogStdDev = p.debtLogStdDev = 0;
    auto& f = config.households.finance;
    f.sharedSavingsProbability = f.sharedDebtProbability = 1;
    auto a = HouseholdGenerator::generate(10000, 42, config);
    auto b = HouseholdGenerator::generate(10000, 42, config);
    check(a.people.size() == 10000 && a.households.size() == b.households.size(), "Population size");
    std::vector<int> membership(a.people.size(), -1);
    std::set<std::tuple<int,int,R>> links;
    std::set<int> supported;
    std::set<H> types;
    for (const auto& h : a.households) {
        types.insert(h.type);
        check(h.memberIds == b.households.at(h.id).memberIds, "Seeded household members");
        double savings = h.sharedSavings, debt = h.sharedDebt;
        for (int id : h.memberIds) {
            const auto& person = a.people.at(id);
            check(person.id == id && membership[id] == -1, "Duplicate member");
            membership[id] = h.id;
            check(person.age == b.people[id].age && person.hourlyWage == b.people[id].hourlyWage,
                  "Seeded profiles");
            savings += person.savings;
            debt += person.debt;
            if (person.age < 18) check(!person.savings && !person.debt, "Child balances");
        }
        check(std::abs(savings - p.medianFinancialBalance) < 1e-8 &&
              std::abs(debt - p.medianUnsecuredDebt) < 1e-8, "Duplicated household balance");
        if (h.memberIds.size() > 1)
            check(h.sharedSavings == p.medianFinancialBalance / 2 && !h.sharedExpenses.empty(),
                  "Missing joint finances");
    }
    check(types.size() == 5, "Missing household types");
    for (auto [from,to,role,obligation] : a.relationships) {
        check(membership.at(from) == membership.at(to) && from != to, "Invalid relationship");
        check(links.emplace(from,to,role).second, "Duplicate relationship");
        if (role == R::Parent) {
            check(a.people[from].age >= a.people[to].age + 18, "Parent age gap");
            const auto& parents = a.people[to].parentIds;
            check(std::count(parents.begin(), parents.end(), from) == 1, "Missing or duplicate parent ID");
            if (obligation == SupportObligation::Mandatory) supported.insert(to);
        }
    }
    for (auto [from,to,role] : links)
        check(links.contains({to,from,role == R::Parent ? R::Child : role == R::Child ? R::Parent : role}),
              "Missing inverse relationship");
    for (auto& person : a.people) {
        check(membership[person.id] >= 0, "Missing membership");
        for (int parent : person.parentIds)
            check(links.contains({parent,person.id,R::Parent}), "Unknown parent ID");
        if (person.age < 18) check(supported.contains(person.id), "Unsupported child");
    }
    int underTen = 0;
    for (const auto& person : a.people) underTen += person.age < 10;
    check(underTen >= 950 && underTen <= 1250, "Young children under- or overrepresented");

    f.sharedSavingsProbability = f.sharedDebtProbability = 0;
    f.sharedExpenseProbabilities.clear();
    auto privateAccounts = HouseholdGenerator::generate(10000, 42, config);
    check(privateAccounts.relationships.size() == a.relationships.size(), "Changed family structure");
    for (const auto& h : privateAccounts.households) {
        check(h.memberIds == a.households.at(h.id).memberIds && h.sharedExpenses.empty() &&
              !h.sharedSavings && !h.sharedDebt, "Finance override affected membership or was ignored");
        for (int id : h.memberIds)
            check(a.people[id].age == privateAccounts.people[id].age &&
                  a.people[id].hourlyWage == privateAccounts.people[id].hourlyWage,
                  "Finance override affected demographics");
    }
    check(HouseholdGenerator::generate(0, 1).people.empty(), "Empty population");
    check(HouseholdGenerator::generate(1, 1).people.front().age >= 18, "Single child");
    auto& c = config.households.composition;
    c.householdTypeDistribution = {{H::Couple, 1}};
    c.householdSizeDistribution = {{2, 1}};
    c.partnerEducationMatch = c.partnerWageCorrelation = 1;
    p.ageWeights = {0,0,0,0,1,0,0,0,0};
    p.initialLaborForceParticipation = 1;
    p.initialUnemploymentRate = 0;
    auto couples = HouseholdGenerator::generate(20, 42, config);
    for (int i = 0; i < 20; i += 2)
        check(couples.people[i].education == couples.people[i+1].education &&
              couples.people[i].hourlyWage == couples.people[i+1].hourlyWage, "Partner correlation");
    try { HouseholdGenerator::generate(5, 42, config); }
    catch (const std::invalid_argument&) { return 0; }
    throw std::runtime_error("Accepted impossible size");
}

#include "systems/PartnershipSystem.hpp"
#include "systems/MortalitySystem.hpp"
#include "systems/FiscalSystem.hpp"
#include "systems/HouseholdSystem.hpp"
#include "systems/TaxSystem.hpp"
#include <cmath>
#include "simulation/Simulation.hpp"
#include <algorithm>
#include <set>
#include <stdexcept>

namespace {
using R = RelationshipType;
using H = HouseholdType;
void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }

struct Family {
    std::vector<Person> people{4};
    std::vector<Household> homes{1};
    std::vector<Relationship> links;
    HouseholdConfig config;
    MonthlyFlows flows;
    int nextId = 1;
    Family() {
        for (int id = 0; id < 4; ++id) {
            people[id].id = id;
            people[id].age = id < 2 ? 36 : 9;
            homes.front().memberIds.push_back(id);
        }
        auto& h = homes.front();
        h.id = 0;
        h.type = H::Family;
        h.sharedSavingsEnabled = h.sharedDebtEnabled = true;
        h.sharedSavings = 98;
        h.sharedDebt = 70;
        auto& bill = h.sharedExpenses.emplace_back();
        bill.participantIds = h.memberIds;
        bill.contributionStrategy = ContributionStrategy::SingleProvider;
        bill.providerId = 1;
        connect(0,1,R::Spouse,R::Spouse);
        parent(0,2); parent(1,2); parent(1,3);
    }
    void connect(int a, int b, R ab, R ba) {
        links.push_back({a,b,ab,config.support.supportObligations.at(ab)});
        links.push_back({b,a,ba,config.support.supportObligations.at(ba)});
    }
    void parent(int a, int b) {
        people[b].parentIds.push_back(a);
        connect(a,b,R::Parent,R::Child);
    }
    void step(int month) {
        flows = {};
        PartnershipSystem::settle(people, homes, links, nextId, config, KeyedRandom(42,month), flows);
    }
};

void transitions() {
    Family f;
    f.config.partnerships = {1,1,1};
    f.step(1);
    check(f.flows.divorces == 1 && f.flows.cohabitations == 0, "Conflicting union events");
    check(f.homes.size() == 2 && f.homes[0].memberIds == std::vector<int>{0,2} &&
          f.homes[1].memberIds == std::vector<int>{1,3}, "Incorrect custody");
    check(f.links.size() == 6 && f.homes[0].sharedExpenses[0].providerId == 0 &&
          f.homes[0].sharedExpenses[0].participantIds == f.homes[0].memberIds, "Stale links or bill");
    check(f.people[1].savings == 49 && f.people[1].debt == 35 &&
          f.homes[0].sharedSavings == 49 && f.homes[0].sharedDebt == 35, "Incorrect property division");
    f.homes[1].sharedSavingsEnabled = f.homes[1].sharedDebtEnabled = true;
    f.homes[1].sharedSavings = 13;
    f.homes[1].sharedDebt = 9;
    f.config.monthlyMarriageProbability = 1;
    f.step(2);
    check(f.flows.cohabitations == 1 && f.flows.marriages == 0 && f.homes.size() == 1 &&
          f.homes[0].memberIds.size() == 4, "Incorrect cohabitation");
    check(f.homes[0].sharedSavings == 62 && f.homes[0].sharedDebt == 44 && f.links.size() == 8,
          "Merge lost joint balances or links");
    f.step(3);
    check(f.flows.separations == 1 && f.flows.marriages == 0 && f.links.size() == 6,
          "Separation and marriage conflicted");
}

void taxesAndSupport() {
    Family f;
    f.config.partnerships.divorceProbability = 1;
    PolicyConfig policy;
    policy.tax.model = IncomeTaxModel::Federal2026;
    Government govt;
    f.people[1].monthlyIncome.wages = 12000;
    FiscalSystem::applyPolicies(f.people, f.links, govt, policy, 1);
    double prior = f.people[1].yearToDateTax;
    f.step(2);
    FiscalSystem::beginMonth(govt);
    FiscalSystem::applyPolicies(f.people, f.links, govt, policy, 2);
    double expected = TaxSystem::accruedTax(f.people[1].yearToDateIncome, 2, FilingStatus::Single, policy);
    check(std::abs(f.people[1].yearToDateTax - expected) < 1e-8 &&
          std::abs(govt.incomeTaxRevenue - (expected - prior)) < 1e-8, "Divorce withholding failed");
    f.flows.childcareEnabled = true;
    HouseholdSystem::settleMonth(f.people, f.homes, f.links, f.config, {}, {}, f.flows, KeyedRandom(42,2));
    check(f.people[2].netSupport > 0 && f.people[0].netSupport == 0 &&
          f.people[1].netSupport < 0, "Nonresident parental support missing");
    double balance = 0;
    for (const auto& p : f.people) balance += p.netSupport;
    check(std::abs(balance) < 1e-8, "Support transfers did not reconcile");
}

void survivorPlacement() {
    Family f;
    f.config.partnerships.divorceProbability = 1;
    f.step(1);
    f.people[0].age = 80;
    f.people[0].assets = 100;
    MortalityConfig death;
    death.annualProbability.assign(81,0);
    death.annualProbability[80] = 1;
    MortalitySystem::settle(f.people, f.homes, f.links, death, KeyedRandom(42,2), 2, f.flows, true);
    check(f.homes.size() == 1 && f.homes[0].memberIds == std::vector<int>{1,3,2} &&
          !f.people[2].publicCare, "Child did not join surviving parent");
    check(f.people[2].savings == 114 && f.people[1].savings == 49, "Former spouse inherited estate");
}

void relatives() {
    Family f;
    f.config.partnerships = {1,0,1};
    f.step(1);
    // A shared deceased parent remains in the ancestry even after active links are removed.
    Person parent;
    parent.id = 4;
    parent.deathMonth = 1;
    f.people.push_back(parent);
    f.people[0].parentIds = f.people[1].parentIds = {4};
    f.step(2);
    check(f.flows.cohabitations == 0 && f.homes.size() == 2, "Related adults matched");
}

void combinedRun() {
    HouseholdConfig households;
    households.partnerships = {.6,.3,.2};
    households.independentLiving.enabled = true;
    households.monthlyMarriageProbability = .5;
    Simulation sim;
    sim.initializePopulation(500, 42, {}, {}, {}, {}, households, MortalityConfig::ssa2023(), {true,.12}, true);
    int events = 0;
    for (int month = 0; month < 60; ++month) {
        sim.step();
        std::vector<int> home(sim.people().size(), -1), partner(home.size(), -1);
        std::set<int> ids;
        for (const auto& h : sim.households()) {
            check(ids.insert(h.id).second && !h.memberIds.empty(), "Duplicate or empty home");
            for (int id : h.memberIds) {
                check(home[id] == -1, "Duplicate membership");
                home[id] = h.id;
            }
        }
        for (const auto& r : sim.relationships()) {
            if (r.type != R::Spouse && r.type != R::Partner) continue;
            check(partner[r.personId] == -1 && r.personId != r.relatedPersonId &&
                  home[r.personId] == home[r.relatedPersonId], "Invalid couple");
            partner[r.personId] = r.relatedPersonId;
        }
        for (const auto& p : sim.people()) {
            check((home[p.id] >= 0) == p.alive(), "Resident missing from home");
            if (partner[p.id] >= 0) check(partner[partner[p.id]] == p.id, "Asymmetric partnership");
        }
        events += sim.monthlyFlows().cohabitations;
    }
    check(events > 0, "Missing partnership events");
}
}
int main() { transitions(); taxesAndSupport(); survivorPlacement(); relatives(); combinedRun(); }

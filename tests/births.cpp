#include "simulation/Simulation.hpp"
#include "systems/BirthSystem.hpp"
#include "systems/HouseholdSystem.hpp"
#include "systems/MortalitySystem.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
void near(double actual, double expected, const char* message) {
    check(std::abs(actual - expected) < 1e-5 + 1e-11 * std::abs(expected), message);
}
void family() {
    using R = RelationshipType;
    std::vector<Person> people(2);
    for (int i = 0; i < 2; ++i) {
        people[i].id = i;
        people[i].age = 30 + i;
    }
    std::vector<Relationship> links{{0,1,R::Spouse}, {1,0,R::Spouse}};
    std::vector<Household> homes(1);
    auto& home = homes.front();
    home.id = 0;
    home.memberIds = {0,1};
    auto& bill = home.sharedExpenses.emplace_back();
    bill.category = ExpenseCategory::Groceries;
    bill.contributionStrategy = ContributionStrategy::Custom;
    bill.participantIds = home.memberIds;
    bill.customWeights = {1,2};
    auto has = [&](int from, int to, R role) {
        return std::count_if(links.begin(), links.end(), [&](const auto& r) {
            return r.personId == from && r.relatedPersonId == to && r.type == role;
        }) == 1;
    };
    for (int month = 1; month <= 2; ++month) {
        MonthlyFlows flows;
        KeyedRandom rng(42, month);
        BirthSystem::settle(people, homes, links, {true,1}, {}, rng, month, flows);
        int id = month + 1;
        check(flows.births == 1 && people.back().id == id && people.back().birthMonth == month,
              "Expected one child per couple");
        check(home.memberIds == bill.participantIds && bill.customWeights.back() == 0,
              "Shared bill did not grow with household");
        for (int parent : {0,1})
            check(has(parent,id,R::Parent) && has(id,parent,R::Child), "Missing parent or child link");
        HouseholdSystem::settleMonth(people, homes, links, {}, {}, {}, flows, rng);
        near(bill.amount, 800 + 125 * month, "Food charged incorrectly");
        near(flows.supportPaid, 100 * month, "Transport and healthcare support");
        near(flows.purchasesReceived, 4600 + 225 * month, "Incorrect monthly cost");
        check(people.back().debt == 0, "Newborn debt");
    }
    check(has(2,3,R::Sibling) && has(3,2,R::Sibling), "Missing sibling link");
    MortalityConfig mortality;
    mortality.annualProbability.resize(32);
    mortality.annualProbability[30] = 1;
    for (int month : {3,4}) {
        MonthlyFlows flows;
        KeyedRandom rng(42, month);
        mortality.annualProbability[31] = month == 4;
        MortalitySystem::settle(people, homes, links, mortality, rng, month, flows);
        BirthSystem::settle(people, homes, links, {true,1}, {}, rng, month, flows);
        check(flows.deaths == 1 && flows.births == (month == 3), "Eligibility after death");
        check(people[2].parentIds == std::vector<int>{0,1} &&
              people[4].parentIds == std::vector<int>{1}, "Parent IDs after death");
        if (month == 3) check(has(1,4,R::Parent) && !has(0,4,R::Parent), "Dead parent");
    }
}

void balance() {
    Simulation sim;
    sim.initializePopulation(500, 42, {}, {}, {}, {}, HouseholdConfig{}, MortalityConfig{{.2}}, {true,.6});
    PolicyConfig policy;
    policy.payroll.enabled = policy.ubiEnabled = true;
    policy.monthlyUBI = 500;
    sim.updatePolicy(policy);
    auto initial = sim.collectStatistics();
    double cash = initial.totalSavings, debt = initial.totalDebt;
    int living = 500, slots = 500;
    bool simultaneous = false;
    for (int month = 1; month <= 60; ++month) {
        sim.step();
        const auto& f = sim.monthlyFlows();
        const auto& s = sim.monthlyHistory().back();
        simultaneous |= s.deaths > 1 && s.births > 0;
        slots += s.births;
        living += s.births - s.deaths;
        check(s.population == living && sim.people().size() == slots, "Population accounting");
        cash -= f.externalCashChange();
        debt += f.loansIssued - f.loanRepayments - f.debtWrittenOff;
        near(s.totalSavings + sim.getGovernment().treasury, cash, "Cash reconciliation");
        near(s.totalDebt, debt, "Debt reconciliation");
        for (int i = slots - s.births; i < slots; ++i) {
            const auto& p = sim.people()[i];
            check(p.id == i && p.age == 0 && p.birthMonth == month && p.alive() &&
                  !p.isEmployed() && p.monthlyIncome.total() == 0 && p.debt == 0, "Newborn state");
        }
    }
    check(simultaneous, "Expected simultaneous births and deaths");
    for (BirthConfig config : {BirthConfig{false,1}, BirthConfig{true,0}}) {
        sim.initializePopulation(500, 42, {}, {}, {}, {}, HouseholdConfig{}, {}, config);
        sim.run(12);
        check(sim.monthlyHistory().size() == 12 && sim.people().size() == 500 &&
              sim.collectStatistics().population == 500, "Reset or disabled births");
    }
}
}

int main() {
    for (double q : {-1., 1.1, std::numeric_limits<double>::quiet_NaN()}) {
        try { BirthConfig{true,q}.validate(); }
        catch (const std::invalid_argument&) { continue; }
        throw std::runtime_error("Invalid birth probability accepted");
    }
    family();
    balance();
}

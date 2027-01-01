#include "systems/HouseholdSystem.hpp"
#include "systems/IndependentLiving.hpp"
#include "systems/MortalitySystem.hpp"
#include "simulation/Simulation.hpp"
#include <cmath>
#include <stdexcept>

namespace {
using R = RelationshipType;
using Move = ResidenceHistory::Move;
void check(bool valid, const char* message) {
    if (!valid) throw std::runtime_error(message);
}
void near(double a, double b, const char* message) { check(std::abs(a-b) < 1e-7, message); }

struct Family {
    LivingCosts costs;
    HouseholdConfig config;
    std::vector<Person> people;
    std::vector<Household> homes{1};
    std::vector<Relationship> links;
    MonthlyFlows flows;
    int nextHome = 1, month = 0;

    Family(int children = 1) : people(children + 1) {
        config.independentLiving = {true, 1, 0, 1};
        config.support.maxSupportFraction = 1;
        costs.food = costs.transportation = costs.healthcare = {};
        costs.housing.fill(1000);
        homes[0].id = 0;
        for (auto& p : people) {
            p.id = &p - people.data();
            p.age = p.id ? 18 : 48;
            homes[0].memberIds.push_back(p.id);
            if (p.id) {
                p.parentIds = {0};
                links.push_back({0,p.id,R::Parent,SupportObligation::Mandatory});
                links.push_back({p.id,0,R::Child});
            }
        }
        auto& bill = homes[0].sharedExpenses.emplace_back();
        bill.participantIds = homes[0].memberIds;
        homes[0].sharedSavings = 800;
        homes[0].sharedDebt = 90;
    }
    void apply() {
        flows = {};
        IndependentLiving::applyMoves(people, homes, links, nextHome, flows);
    }
    void step() {
        apply();
        HouseholdSystem::settleMonth(people, homes, links, config, costs, {}, flows, KeyedRandom(42, ++month));
    }
};

void transitions() {
    Family f;
    auto& child = f.people[1];
    auto& parent = f.people[0];
    parent.monthlyIncome.wages = 1000;
    child.monthlyIncome.wages = 800;
    child.savings = 10000;
    for (int i = 0; i < 4; ++i) f.step();
    check(child.residence.pending == Move::None, "Savings or parent's old shared rent funded departure");
    parent.monthlyIncome.wages = 1300;
    child.isStudent = true;
    f.costs.studentEducation = 100;
    f.step();
    check(child.residence.pending == Move::None, "Enrollment multiplier ignored");
    f.config.independentLiving.studentMultiplier = 1;
    f.step();
    check(child.residence.pending == Move::Leave, "Affordable parent-supported departure missing");
    const double personal = child.netWorth();
    f.apply();
    check(f.homes.size() == 2 && f.flows.departures == 1 && f.homes[1].memberIds == std::vector<int>{1},
          "New single home missing");
    near(child.netWorth(), personal, "Move changed personal balances");
    near(f.homes[0].sharedSavings, 800, "Move changed joint savings");
    near(f.homes[0].sharedDebt, 90, "Move changed joint debt");
    f.step();
    near(child.netSupport, 300, "Tuition or cross-home support mispriced");
    near(parent.monthlyExpenses.housing, 1000, "Remaining resident's housing share");
    near(parent.netSupport + child.netSupport, 0, "Unbalanced transfers");
    child.isStudent = false;
    f.step();
    near(child.netSupport, 200, "Support ended on leaving school");
    parent.monthlyIncome.wages = 1000;
    f.step();
    f.step();
    child.monthlyIncome.wages = 1000;
    f.step();
    check(!child.residence.shortMonths, "Covered month failed to reset shortfall streak");
    child.monthlyIncome.wages = 800;
    f.step();
    f.step();
    check(child.residence.pending == Move::None, "Early return");
    f.step();
    check(child.residence.pending == Move::Return, "Third short month failed to trigger return");
    f.apply();
    check(f.homes.size() == 1 && f.flows.returnsHome == 1 &&
          f.homes[0].sharedExpenses[0].participantIds == std::vector<int>({0,1}), "Return membership or bills");
    near(f.homes[0].sharedDebt, 90, "Return moved household debt");
}

void siblings() {
    Family f(2);
    f.people[1].residence.pending = Move::Leave;
    f.apply();
    f.people[0].monthlyIncome.wages = 800; // $300 left after the $500 share.
    f.people[1].monthlyIncome.wages = 600; // $400 gap away.
    f.people[2].monthlyIncome.wages = 300; // $200 gap at home.
    f.step();
    near(f.people[1].netSupport, 200, "Nonresident sibling share");
    near(f.people[2].netSupport, 100, "Resident sibling share");
    f.config.support.voluntarySupportProbability = 1;
    f.links.push_back({2,1,R::Sibling,SupportObligation::Voluntary});
    f.people[2].monthlyIncome.wages = 1000;
    f.step();
    near(f.people[2].netSupport, -400, "Sibling-to-sibling transfer across homes");
    f.people[0].savings = 1000;
    f.people[0].assets = f.people[0].debt = 0;
    double before1 = f.people[1].savings, before2 = f.people[2].savings;
    MortalityConfig mortality;
    mortality.annualProbability.resize(50);
    mortality.annualProbability[48] = 1;
    MortalitySystem::settle(f.people, f.homes, f.links, mortality, KeyedRandom(42,8), 8, f.flows);
    near(f.people[1].savings - before1, 500, "Nonresident inheritance");
    near(f.people[2].savings - before2, 500, "Resident inheritance");
    mortality.annualProbability[18] = 1;
    MortalitySystem::settle(f.people, f.homes, f.links, mortality, KeyedRandom(42,9), 9, f.flows);
    check(f.people[1].parentIds == std::vector<int>{0}, "Historical parent ID lost");
}

void simultaneous() {
    Family f(2);
    f.people[0].monthlyIncome.wages = 1200;
    for (int i : {1,2}) f.people[i].monthlyIncome.wages = 500;
    f.step();
    f.step();
    check(f.people[1].residence.pending == Move::None, "Missing three-month history gate");
    f.step();
    check(f.people[1].residence.pending == Move::Leave && f.people[2].residence.pending == Move::None,
          "Concurrent moves oversubscribed parent's future surplus");
    f.links.push_back({1,2,R::Partner});
    f.apply();
    check(f.homes.size() == 1, "Pending move split partners");
}

void siblingsFutureBills() {
    Family f(2);
    f.people[0].monthlyIncome.wages = 1200;
    f.people[1].monthlyIncome.wages = 500;
    f.people[2].monthlyIncome.wages = 200;
    for (int i = 0; i < 3; ++i) f.step();
    check(f.people[1].residence.pending == Move::None,
          "Departure ignored sibling's higher rent after move");
}

void twoParents() {
    Family f(2);
    f.people[2].parentIds.clear();
    f.people[1].parentIds.push_back(2);
    f.links = {{0,1,R::Parent}, {2,1,R::Parent}};
    f.people[0].monthlyIncome.wages = f.people[2].monthlyIncome.wages = 1500;
    f.people[1].monthlyIncome.wages = 100;
    f.step();
    near(f.people[1].netSupport, 1000. / 3 - 100, "Multi-parent overpayment");
    near(f.people[0].netSupport, f.people[2].netSupport, "Equal offers split unevenly");
    f.step();
    f.step();
    check(f.people[1].residence.pending == Move::Leave, "Two-parent support ignored");
    f.people[2].deathMonth = 4;
    f.apply();
    check(f.homes.size() == 1, "Departure used deceased parent's pledge");
}

void billChanges() {
    Family f(2);
    auto& bills = f.homes[0].sharedExpenses;
    bills[0].fixedAmount = 1500;
    bills[0].contributionStrategy = ContributionStrategy::Custom;
    bills[0].customWeights = {1, 8, 3};
    auto& tuition = bills.emplace_back();
    tuition.category = ExpenseCategory::Education;
    tuition.participantIds = {0,1};
    tuition.contributionStrategy = ContributionStrategy::SingleProvider;
    tuition.providerId = 0;
    auto& transport = bills.emplace_back();
    transport.category = ExpenseCategory::Transportation;
    transport.participantIds = {0,1,2};
    transport.contributionStrategy = ContributionStrategy::SingleProvider;
    transport.providerId = 1;
    f.people[1].isStudent = true;
    f.costs.studentEducation = 100;
    for (auto& p : f.people) p.monthlyIncome.wages = 2000;
    f.step();
    near(f.people[0].monthlyExpenses.education, 100, "Direct tuition payment missing");
    near(f.people[1].monthlyExpenses.education + f.people[1].netSupport, 0, "Tuition counted twice");
    f.people[1].residence.pending = Move::Leave;
    f.step();
    const auto& home = f.homes[0];
    near(home.sharedExpenses[0].amount, 1500, "Fixed bill changed");
    near(f.people[2].monthlyExpenses.housing, 1125, "Custom weights lost alignment");
    check(home.sharedExpenses[2].providerId == 0, "Provider tie break");
    near(f.people[1].monthlyExpenses.education, 100, "Nonresident tuition missing");
    near(f.people[0].monthlyExpenses.education, 0, "Former home still charged tuition");
    f.people[1].residence.pending = Move::Return;
    f.step();
    near(f.homes[0].sharedExpenses[0].customWeights.back(), 2, "Return weight");
    check(f.homes[0].sharedExpenses[1].participantIds == std::vector<int>{0}, "Named bill expanded on return");
}

void balancedPopulation() {
    HouseholdConfig config;
    config.independentLiving = {true, 1, 1, 1};
    MortalityConfig mortality{{.03}};
    Simulation sim;
    sim.initializePopulation(250, 42, {}, {}, {}, {}, config, mortality, {true,.15}, true);
    auto opening = sim.collectStatistics();
    double cash = opening.totalSavings, debt = opening.totalDebt;
    int departures = 0;
    for (int i = 0; i < 120; ++i) {
        sim.step();
        const auto& f = sim.monthlyFlows();
        const auto& s = sim.monthlyHistory().back();
        cash -= f.externalCashChange();
        debt += f.loansIssued - f.loanRepayments - f.debtWrittenOff;
        check(std::abs(s.totalSavings + sim.getGovernment().treasury - cash) < 1e-5, "Cash reconciliation");
        check(std::abs(s.totalDebt - debt) < 1e-5, "Debt reconciliation");
        departures += f.departures;
    }
    check(departures > 0, "No moves in combined run");
}

void replay() {
    HouseholdConfig config;
    config.independentLiving = {true, 1, 1, 1};
    Simulation a, b;
    for (auto* sim : {&a,&b}) {
        sim->initializePopulation(200, 18, {}, {}, {}, {}, config);
        PolicyConfig policy;
        policy.ubiEnabled = true;
        policy.monthlyUBI = 15000;
        sim->updatePolicy(policy);
        sim->run(60);
    }
    int departures = 0;
    for (size_t i = 0; i < a.monthlyHistory().size(); ++i) {
        const auto& x = a.monthlyHistory()[i];
        const auto& y = b.monthlyHistory()[i];
        check(x.departures == y.departures && x.households == y.households && x.totalSavings == y.totalSavings,
              "Seeded replay differs");
        departures += x.departures;
    }
    check(departures > 0, "No departures through simulation entry point");
}
}
int main() {
    transitions();
    simultaneous();
    siblings();
    billChanges();
    siblingsFutureBills();
    twoParents();
    balancedPopulation();
    replay();
}

#include "simulation/Experiment.hpp"
#include "simulation/Simulation.hpp"
#include "systems/HouseholdSystem.hpp"
#include "systems/MortalitySystem.hpp"
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
void check(bool ok, const char* label) {
    if (!ok) throw std::runtime_error(label);
}
void near(double a, double b, const char* label) {
    check(std::abs(a - b) < 1e-5 + 1e-11 * std::abs(b), label);
}
void estate(bool adult) {
    std::vector<Person> people(4);
    for (int i = 0; i < 4; ++i) {
        people[i].id = i;
        people[i].age = i < 2 ? 80 : 8;
    }
    if (adult) people[3].age = 40;
    people[0].savings = 300;
    people[0].assets = 50;
    people[0].debt = 100;
    people[1].debt = 400;
    std::vector<Household> homes(1);
    auto& h = homes.front();
    h.memberIds = {0,1,2,3};
    h.sharedSavingsEnabled = h.sharedDebtEnabled = true;
    h.sharedSavings = 40;
    h.sharedDebt = 80;
    auto& bill = h.sharedExpenses.emplace_back();
    bill.providerId = 0;
    bill.participantIds = h.memberIds;
    bill.contributionStrategy = ContributionStrategy::SingleProvider;
    using R = RelationshipType;
    std::vector<Relationship> links{{0,1,R::Spouse}, {1,0,R::Spouse},
        {0,2,R::Parent,SupportObligation::Mandatory}, {0,3,R::Parent}};
    MortalityConfig config;
    config.annualProbability.resize(81);
    config.annualProbability[80] = 1;
    MonthlyFlows f;
    const KeyedRandom rng(3,1);
    MortalitySystem::settle(people, homes, links, config, rng, 1, f);
    check(f.deaths == 2 && !people[1].alive() && people[0].id == 0, "Death selection");
    check(h.memberIds == std::vector<int>{2,3}, "Survivor membership");
    near(people[2].savings, 125, "Equal inheritance");
    near(people[3].savings, 125, "Surviving heir");
    near(f.inherited, 250, "Simultaneous death precedence");
    near(f.estateAssetSales, 50, "Asset sale");
    near(f.estateRepayments, adult ? 100 : 140, "Estate repayment");
    near(f.debtWrittenOff, adult ? 400 : 440, "Lender loss");
    if (adult) {
        check(links.size() == 1 && links.front().type == R::Guardian && links[0].personId == 3,
              "Guardian replacement");
        check(h.sharedExpenses.front().providerId == 3 && h.sharedDebt == 80, "Joint account preserved");
    } else {
        check(links.empty() && h.sharedDebt == 0 && h.sharedSavings == 0, "Joint closure");
    }
    HouseholdSystem::settleMonth(people, homes, links, {}, {}, {}, f, rng);
    near(people[2].debt, 0, "Dependent incurred debt");
    near(f.publicCare, adult ? 0 : 200, "Public support");
}
void conservation(bool households) {
    Simulation sim;
    sim.initializePopulation(500, 42, {}, {}, {}, {},
        households ? std::optional{HouseholdConfig{}} : std::nullopt, MortalityConfig{{.35}});
    PolicyConfig policy;
    policy.payroll.enabled = policy.ubiEnabled = true;
    policy.tax.model = IncomeTaxModel::Federal2026;
    policy.monthlyUBI = 500;
    sim.updatePolicy(policy);
    auto initial = sim.collectStatistics();
    double cash = initial.totalSavings, debt = initial.totalDebt;
    int remaining = 500;
    for (int m = 1; m <= 120; ++m) {
        sim.step();
        const auto& f = sim.monthlyFlows();
        const auto& s = sim.monthlyHistory().back();
        remaining -= s.deaths;
        check(remaining == s.population && sim.people().size() == 500, "Population balance");
        cash -= f.externalCashChange();
        debt += f.loansIssued - f.loanRepayments - f.debtWrittenOff;
        near(s.totalSavings + sim.getGovernment().treasury, cash, "Cash reconciliation");
        near(s.totalDebt, debt, "Debt reconciliation");
        int adults = 0;
        for (const auto& p : sim.people()) {
            if (!p.alive()) check(!p.isEmployed() && p.monthlyIncome.total() == 0 &&
                p.monthlyExpenses.total() == 0 && p.netWorth() == 0, "Activity after death");
            else adults += p.age >= 18;
        }
        near(s.ubiExpenditure, 500 * adults, "UBI for living adults");
        for (const auto& r : sim.relationships())
            check(sim.people()[r.personId].alive() && sim.people()[r.relatedPersonId].alive(), "Stale link");
    }
    check(remaining < 50, "Mortality never applied");
    sim.initializePopulation(500, 42);
    sim.step();
    check(sim.collectStatistics().population == 500, "Reset did not clear mortality");
}
}

int main() {
    const auto table = MortalityConfig::ssa2023();
    check(table.annualProbability.size() == 120, "Missing ages");
    for (int age : {0, 20, 80, 119})
        near(std::pow(1 - table.monthlyProbability(age), 12), 1 - table.annualProbability[age], "Annual survival");
    for (double q : {-1., 1.1, std::numeric_limits<double>::quiet_NaN()}) {
        try { MortalityConfig{{q}}.validate(); }
        catch (const std::invalid_argument&) { continue; }
        throw std::runtime_error("Invalid mortality accepted");
    }
    estate(true);
    estate(false);
    conservation(true);
    conservation(false);
    ScenarioConfig all;
    all.useHouseholds = true;
    all.mortality.annualProbability = {1};
    Experiment study(20, 42, 3, 0);
    study.addScenario("all", all);
    study.run();
    auto& rows = study.results("all");
    check(rows[0].deaths == 20 && rows[1].deaths == 0 && rows[2].population == 0 &&
          rows[2].households == 0, "Extinction");
    const auto& trace = study.personCsv("all");
    check(trace.find("Deceased") != std::string::npos && trace.find("\n2,") == std::string::npos,
          "Trace should stop at death");
}

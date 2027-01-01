#include "statistics/StatisticsSystem.hpp"
#include "statistics/Hardship.hpp"
#include <cmath>
#include <stdexcept>

namespace {
void check(double actual, double expected, const char* metric) {
    if (!(std::abs(actual - expected) < 1e-9)) throw std::runtime_error(metric);
}
}

int main() {
    Hardship history(100, 20);
    history.record(40, 60, 20);
    history.record(70, 0, 30);
    history.record(1e-12, 0, 25);
    history.record(15, 0, 40);
    check(history.months, 4, "observed months");
    check(history.shortMonths, 3, "shortfall months");
    check(history.longest, 2, "longest shortfall");
    check(history.consecutive, 1, "current shortfall");
    check(history.recoveries, 1, "completed spells");
    check(history.totalGap, 125, "cumulative shortfall");
    check(history.depletionEvents, 1, "savings exhausted once");
    check(history.borrowingMonths, 2, "borrowing months");
    check(history.totalBorrowed, 25, "principal issued before repayments");

    const auto empty = StatisticsSystem::collect({}, {}, {}, 0);
    check(empty.adultMedianNetWorth, 0, "empty adult median");
    check(empty.shareNegativeNetWorth, 0, "empty negative wealth share");
    check(empty.adultEssentialsShortfallRate, 0, "empty affordability rate");
    check(empty.meanIncome, 0, "empty mean");
    check(empty.medianNetWorth, 0, "empty median");
    check(empty.unemploymentRate, 0, "empty labor force");
    check(empty.laborForceParticipationRate, 0, "empty participation");
    check(empty.savingsRate, 0, "zero disposable income");
    check(empty.giniCoefficient, 0, "empty Gini");

    std::vector<Person> people(4);
    people[0].employmentStatus = EmploymentStatus::SelfEmployed;
    people[0].monthlyIncome.other = 300;
    people[0].monthlyExpenses.taxes = 50;
    people[0].savings = 100;
    people[1].employmentStatus = EmploymentStatus::Unemployed;
    people[1].monthlyIncome.governmentTransfers = 100;
    people[1].debt = 200;
    people[2].employmentStatus = EmploymentStatus::Retired;
    people[2].assets = 10;
    people[2].debt = 30;
    people[3].age = 12;
    people[3].isStudent = true;
    people[0].monthlyExpenses.housing = 251; // More than after-tax income, despite savings.
    people[1].monthlyExpenses.food = 100; // Exactly covered by transfers.
    people[1].monthlyExpenses.unexpected = 200;
    people[2].monthlyExpenses.education = 200;
    people[3].monthlyExpenses.housing = 50; // Excluded from the adult denominator.
    Government government;
    government.incomeTaxRevenue = 50;
    government.unemploymentExpenditure = 80;
    government.ubiExpenditure = 20;
    MonthlyFlows flows;
    flows.purchasesReceived = 420;
    const auto s = StatisticsSystem::collect(people, government, flows, 7);
    check(s.month, 7, "month");
    check(s.population, 4, "population");
    check(s.students, 1, "students");
    check(s.outsideLaborForce, 1, "child excluded, retiree included");
    check(s.unemploymentRate, 0.5, "unemployment");
    check(s.laborForceParticipationRate, 2.0 / 3, "participation");
    check(s.meanIncome, 100, "mean income");
    check(s.medianIncome, 50, "even median income");
    check(s.giniCoefficient, 0.625, "income Gini");
    check(s.disposableIncome, 350, "after-tax income");
    check(s.savingsRate, -0.2, "dissaving");
    check(s.meanSavings, 25, "mean savings");
    check(s.medianSavings, 0, "median savings");
    check(s.meanDebt, 57.5, "mean debt");
    check(s.medianDebt, 15, "median debt");
    check(s.shareInDebt, 0.5, "share in debt");
    check(s.medianNetWorth, -10, "negative median net worth");
    check(s.adultMedianNetWorth, -20, "adult median excludes child");
    check(s.shareNegativeNetWorth, 0.5, "negative wealth excludes zero balances");
    check(s.adultEssentialsShortfallRate, 1.0 / 3, "shortfall uses after-tax income and core costs");
    check(s.budgetBalance, -50, "deficit");
    check(s.governmentExpenditure, 100, "benefits");

    people[0].debt = 50; // Still positive net worth.
    people[3].age = 18;
    people[3].monthlyExpenses = {.transportation = 30, .healthcare = 20};
    const auto adults = StatisticsSystem::collect(people, government, flows, 7);
    check(adults.adultMedianNetWorth, -10, "even adult median");
    check(adults.shareNegativeNetWorth, 0.5, "debt alone does not imply negative wealth");
    check(adults.adultEssentialsShortfallRate, 0.5, "age 18 included");
    people[0].debt = 0;
    people.resize(3);
    for (auto& p : people) p.monthlyIncome = {.wages = 100};
    const auto equal = StatisticsSystem::collect(people, {}, {}, 8);
    check(equal.giniCoefficient, 0, "equal income");
    check(equal.medianDebt, 30, "odd median debt");
    check(equal.medianIncome, 100, "odd median income");
}

#include "generators/PopulationGenerator.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void testTertiles() {
    using B = IncomeBracket;
    std::vector<Person> people(12);
    // Six earners in reverse order, plus six people without earnings.
    for (int i = 0; i < 6; ++i) {
        auto& p = people[i];
        p.id = i;
        p.employmentStatus = EmploymentStatus::Employed;
        p.hourlyWage = 20;
        p.weeklyWorkHours = 30 - 5 * i;
    }
    EmploymentSystem::assignIncomeBrackets(people);
    for (int i = 0; i < 12; ++i) {
        const auto expected = i < 2 ? B::HighIncome : i < 4 ? B::MiddleIncome : B::LowIncome;
        check(people[i].incomeBracket == expected, "Incorrect income tertile");
        if (i < 6) check(people[i].id == i, "Ranking reordered population");
    }
    for (auto& p : people) p.weeklyWorkHours = 20;
    EmploymentSystem::assignIncomeBrackets(people);
    for (int i = 0; i < 6; ++i)
        check(people[i].incomeBracket == B::MiddleIncome, "Equal earners split across brackets");
}

int main() {
    testTertiles();
    constexpr int n = 50000;
    auto people = PopulationGenerator::generate(n, 42);
    auto repeat = PopulationGenerator::generate(n, 42);
    std::vector<double> savings, debts, wages;
    int adults = 0, eligible = 0, participants = 0, unemployed = 0, partTime = 0;
    int children = 0, older = 0, bachelors = 0;
    for (int i = 0; i < n; ++i) {
        const auto& p = people.at(i);
        check(p.id == i && p.savings == repeat[i].savings && p.debt == repeat[i].debt,
              "IDs or reproducibility");
        const auto& q = repeat[i];
        check(p.age == q.age && p.education == q.education && p.employmentStatus == q.employmentStatus
              && p.hourlyWage == q.hourlyWage && p.weeklyWorkHours == q.weeklyWorkHours, "repeatability");
        check(p.age >= 0 && p.age <= 100, "age");
        children += p.age < 10;
        if (p.age >= 25) {
            ++older;
            bachelors += p.education == EducationLevel::Bachelor;
        }
        if (p.age < 18) {
            check(p.savings == 0 && p.debt == 0 && p.education <= EducationLevel::SomeHighSchool, "minor");
        } else ++adults;
        if (p.age < 16) check(p.employmentStatus == EmploymentStatus::OutsideLaborForce, "child labor");
        else ++eligible;
        participants += p.employmentStatus != EmploymentStatus::OutsideLaborForce;
        unemployed += p.employmentStatus == EmploymentStatus::Unemployed;
        if (p.isEmployed()) {
            check(p.hourlyWage > 0 && std::isfinite(p.hourlyWage), "wage");
            check(p.weeklyWorkHours == 20 || p.weeklyWorkHours == 40, "hours");
            partTime += p.weeklyWorkHours == 20;
            wages.push_back(p.hourlyWage);
        } else check(p.hourlyWage == 0 && p.weeklyWorkHours == 0, "unpaid");
        check(p.savings >= 0 && p.debt >= 0 && std::isfinite(p.netWorth()), "invalid balance");
        if (p.savings > 0) savings.push_back(p.savings);
        if (p.debt > 0) debts.push_back(p.debt);
    }
    check(std::abs(double(children)/n - 0.11) < 0.01, "age weights");
    check(older && std::abs(double(bachelors)/older - 0.237) < 0.015, "education");
    check(eligible && std::abs(double(participants)/eligible - 0.618) < 0.015, "participation");
    check(participants && std::abs(double(unemployed)/participants - 0.04) < 0.01, "unemployment");
    check(!wages.empty() && std::abs(double(partTime)/wages.size() - 0.169) < 0.015, "part time");
    auto verify = [](auto& values, int denominator, double rate, double median) {
        check(std::abs(double(values.size()) / denominator - rate) < 0.015, "ownership rate");
        std::sort(values.begin(), values.end());
        check(std::abs(values[values.size()/2] / median - 1) < 0.06, "holder median");
    };
    verify(wages, participants, 0.96, 24.51);
    verify(savings, adults, 0.96, 10080);
    verify(debts, adults, 0.554, 10000);
    PopulationConfig config;
    config.ageWeights = {0,0,0,1};
    config.educationWeights = {0,0,0,0,0,1};
    config.initialLaborForceParticipation = 1;
    config.initialUnemploymentRate = 0;
    config.financialAccountOwnershipRate = 0;
    config.unsecuredDebtRate = 1;
    config.debtLogStdDev = 0;
    config.medianUnsecuredDebt = 321;
    EmploymentConfig jobs;
    jobs.partTimeProbability = 1;
    jobs.partTimeHours = 13;
    jobs.wageLogStdDev = 0;
    jobs.medianHourlyWage = 32;
    jobs.monthlyJobLossProbability = 1;
    for (const auto& p : PopulationGenerator::generate(100, 42, config, jobs)) {
        check(p.age >= 30 && p.age <= 39 && p.education == EducationLevel::Bachelor, "custom demographics");
        check(p.isEmployed() && p.hourlyWage == 32 && p.weeklyWorkHours == 13, "custom work");
        check(p.savings == 0 && p.netWorth() == -321, "custom config");
    }
    // Changing initial unemployment should preserve each remaining worker's job draws.
    auto allWorking = PopulationGenerator::generate(100, 42, config);
    auto mixed = config;
    mixed.initialUnemploymentRate = 0.5;
    int stillWorking = 0;
    for (const auto& p : PopulationGenerator::generate(100, 42, mixed)) {
        if (!p.isEmployed()) continue;
        ++stillWorking;
        const auto& original = allWorking.at(p.id);
        check(p.hourlyWage == original.hourlyWage && p.weeklyWorkHours == original.weeklyWorkHours,
              "initial unemployment shifted job draws");
    }
    check(stillWorking > 0 && stillWorking < 100, "expected mixed employment");
    check(PopulationGenerator::generate(0, 42).empty(), "empty population");
    config.unsecuredDebtRate = 2;
    try {
        PopulationGenerator::generate(1, 42, config);
    } catch (const std::invalid_argument&) {
        return 0;
    }
    throw std::runtime_error("invalid probability accepted");
}

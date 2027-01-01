#include "simulation/Simulation.hpp"
#include "systems/EmploymentSystem.hpp"
#include <cmath>
#include <stdexcept>
#include <vector>

namespace {
using Status = EmploymentStatus;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

PopulationConfig workingAdults() {
    PopulationConfig config;
    config.ageWeights = {0, 0, 0, 1};
    config.initialLaborForceParticipation = 1;
    config.initialUnemploymentRate = 0;
    return config;
}

EmploymentConfig fixedLaborForce() {
    EmploymentConfig jobs;
    jobs.retirementSavingsYears = 0;
    jobs.monthlyStartSearchingProbability = 0;
    jobs.monthlyStopSearchingProbability = 0;
    jobs.monthlyQuitAndLeaveProbability = 0;
    return jobs;
}

void testAgeTransitions() {
    auto jobs = fixedLaborForce();
    jobs.monthlyJobLossProbability = 1;
    jobs.monthlyJobFindingProbability = 1;
    jobs.transitionsByAge = {{18, {.directHire = 1}}, {25, {.startSearch = 1}},
                             {55, {.leave = 1}}, {65, {.retire = 1}}};
    jobs.validate();
    Person p;
    p.id = 3;
    auto update = [&](int age, Status status) {
        p.age = age;
        p.employmentStatus = status;
        EmploymentSystem::updateLaborForceParticipation(p, jobs, KeyedRandom(42, 1));
        return p.employmentStatus;
    };
    check(update(17, Status::OutsideLaborForce) == Status::OutsideLaborForce, "Early entry");
    check(update(24, Status::OutsideLaborForce) == Status::Employed && p.hourlyWage > 0, "Direct hire");
    check(update(64, Status::Employed) == Status::OutsideLaborForce && p.hourlyWage == 0, "Exit");
    check(update(25, Status::OutsideLaborForce) == Status::Unemployed, "Search entry");
    check(update(65, Status::Unemployed) == Status::Retired, "Retire from search");
    check(update(70, Status::Retired) == Status::Retired, "Retirement reversed");
    auto adults = workingAdults();
    adults.initialLaborForceParticipation = 0;
    jobs.transitionsByAge = {{16, {.directHire = 1}}};
    Simulation sim;
    sim.initializePopulation(100, 3, adults, jobs);
    sim.step();
    for (const auto& worker : sim.people())
        check(worker.isEmployed() && worker.monthlyIncome.wages > 0, "Direct hire lost job in same month");
    jobs.transitionsByAge = {{16, {.retire = 1}}};
    sim.initializePopulation(100, 3, workingAdults(), jobs);
    sim.step();
    for (const auto& worker : sim.people())
        check(worker.employmentStatus == Status::Retired && worker.monthlyIncome.wages == 0 &&
              worker.weeklyWorkHours == 0, "Retired worker retained wages");
}

void testBirthday() {
    PopulationConfig teens;
    teens.ageWeights = {0, 1};
    teens.initialUnemploymentRate = 0;
    teens.participationByAge = {{16, 0}, {17, 1}, {18, 0}};
    Simulation sim;
    sim.initializePopulation(300, 42, teens, fixedLaborForce());
    std::vector<int> cohort;
    for (const auto& p : sim.people()) {
        check(p.isEmployed() == (p.age == 17), "Age-specific initial participation");
        if (p.age == 17) cohort.push_back(p.id);
    }
    check(!cohort.empty(), "Missing age boundary cohort");
    PolicyConfig policy;
    policy.ubiEnabled = true;
    policy.monthlyUBI = 500;
    policy.unemploymentBenefitsEnabled = false; // Isolate the UBI age boundary.
    sim.updatePolicy(policy);
    sim.run(12);
    for (int id : cohort) {
        const auto& p = sim.people().at(id);
        check(p.age == 17 && p.monthlyIncome.governmentTransfers == 0 &&
              p.monthlyExpenses.essentials() == 0, "Month 12 billed or reported as adult");
    }
    sim.step();
    for (int id : cohort) {
        const auto& p = sim.people().at(id);
        check(p.age == 18 && p.monthlyIncome.governmentTransfers == 500 &&
              p.monthlyExpenses.essentials() > 0, "Month 13 missing adult eligibility");
    }
}

void testGraduation() {
    auto teens = workingAdults();
    teens.ageWeights = {0, 1};
    auto jobs = fixedLaborForce();
    jobs.monthlyJobLossProbability = 0;
    jobs.monthlyJobFindingProbability = 0;
    for (double participation : {0.0, 1.0}) {
        teens.initialLaborForceParticipation = participation;
        Simulation sim;
        EducationConfig school;
        school.programs.at(EducationLevel::HighSchool).monthlyDropoutProbability = 0;
        school.pathways.clear();
        sim.initializePopulation(200, 42, teens, jobs, school);
        sim.run(11);
        int graduates = 0;
        for (const auto& p : sim.people()) {
            if (p.age != 17) continue;
            check(p.isStudent, "Student graduated before turning 18");
            ++graduates;
        }
        check(graduates > 0, "Missing graduation cohort");
        sim.step();
        for (const auto& p : sim.people()) {
            if (p.age != 17) continue;
            check(!p.isStudent && p.education == EducationLevel::HighSchool, "Missing diploma");
            check(p.employmentStatus == (participation ? Status::Employed : Status::OutsideLaborForce),
                  "Graduation changed employment");
        }
    }
}

void testRetirement() {
    auto jobs = fixedLaborForce();
    jobs.retirementSavingsYears = 2;
    jobs.monthlyJobLossProbability = 1;
    auto adults = workingAdults();
    adults.financialAccountOwnershipRate = 1;
    adults.savingsLogStdDev = 0;
    adults.medianFinancialBalance = 24000;
    adults.unsecuredDebtRate = 0;
    LivingCosts costs;
    costs.housing[1] = 100; // Total monthly essentials = 1000
    Simulation sim(costs);
    sim.initializePopulation(1, 42, adults, jobs, {}, FinancialShockConfig{0, 0, 0});
    sim.step();
    const auto& p = sim.people().at(0);
    check(p.employmentStatus == Status::Retired && p.hourlyWage == 0 && p.weeklyWorkHours == 0 &&
          p.monthlyIncome.wages == 0 && p.monthlyIncome.governmentTransfers == 0 &&
          p.savings == 23000, "Debt-free worker at threshold should retire and spend savings");
    sim.step();
    auto stats = sim.collectStatistics();
    check(stats.retired == 1 && stats.outsideLaborForce == 1 && stats.employed + stats.unemployed == 0,
          "Retirement should persist after spending down savings");

    Person worker;
    worker.age = 90;
    worker.employmentStatus = Status::Employed;
    worker.savings = 23999;
    EmploymentSystem::updateRetirement(worker, jobs, 1000);
    check(worker.isEmployed(), "Age alone triggered retirement");
    worker.savings = 50000;
    worker.debt = 1;
    EmploymentSystem::updateRetirement(worker, jobs, 1000);
    check(worker.isEmployed(), "Retired while in debt");
    worker.debt = 0;
    EmploymentSystem::updateRetirement(worker, jobs, 1000);
    check(worker.employmentStatus == Status::Retired, "Debt-free worker failed to retire");
}

void testParticipation() {
    auto jobs = fixedLaborForce();
    jobs.monthlyStartSearchingProbability = 1;
    jobs.monthlyStopSearchingProbability = 1;
    jobs.monthlyQuitAndLeaveProbability = 1;
    jobs.monthlyJobFindingProbability = 1;
    jobs.monthlyJobLossProbability = 1;
    Simulation sim;
    sim.initializePopulation(1, 42, workingAdults(), jobs);
    const auto& p = sim.people().at(0);
    sim.step();
    check(p.employmentStatus == Status::OutsideLaborForce && p.hourlyWage == 0 &&
          p.weeklyWorkHours == 0 && p.monthlyIncome.wages == 0 &&
          p.monthlyIncome.governmentTransfers == 0, "Voluntary exit should end pay without benefits");
    sim.step();
    auto stats = sim.collectStatistics();
    check(stats.unemployed == 1 && stats.employed == 0 && stats.outsideLaborForce == 0 &&
          p.monthlyIncome.governmentTransfers > 0, "New job seeker should spend a month unemployed");
    sim.step();
    stats = sim.collectStatistics();
    check(stats.unemployed == 0 && stats.employed == 0 && stats.outsideLaborForce == 1 &&
          p.monthlyIncome.governmentTransfers == 0, "Stopping search should end benefits without a hire");

    Person student;
    student.age = 15;
    student.isStudent = true;
    KeyedRandom rng{42, 1};
    EmploymentSystem::updateLaborForceParticipation(student, jobs, rng);
    check(student.employmentStatus == Status::OutsideLaborForce, "Underage job seeker");
    student.age = 16;
    EmploymentSystem::updateLaborForceParticipation(student, jobs, rng);
    check(student.employmentStatus == Status::Unemployed, "Eligible student cannot enter workforce");
    for (auto status : {Status::Retired, Status::SelfEmployed}) {
        Person other;
        other.employmentStatus = status;
        EmploymentSystem::updateLaborForceParticipation(other, jobs, rng);
        check(other.employmentStatus == status, "Unexpected participation change");
    }

    jobs.monthlyStartSearchingProbability = 1.1;
    try {
        sim.initializePopulation(1, 42, workingAdults(), jobs);
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Invalid participation probability accepted");
}

void testTransitions() {
    auto jobs = fixedLaborForce();
    jobs.monthlyJobLossProbability = 0;
    jobs.monthlyJobFindingProbability = 0;
    jobs.medianHourlyWage = 30;
    jobs.wageLogStdDev = 0.5;
    jobs.fullTimeHours = 36;
    KeyedRandom rng{42, 1};
    Person p;
    EmploymentSystem::hire(p, jobs, false, 1);
    p.employerId = 12;
    EmploymentSystem::updateEmployment(p, jobs, rng);
    check(p.employmentStatus == Status::Employed && p.weeklyWorkHours == 36,
          "Zero job loss probability should preserve full-time work");
    check(std::abs(p.hourlyWage - 30 * std::exp(0.5)) < 1e-9, "Incorrect wage shock");

    jobs.monthlyJobLossProbability = 1;
    EmploymentSystem::updateEmployment(p, jobs, rng);
    check(p.employmentStatus == Status::Unemployed && p.employerId == -1 &&
          p.hourlyWage == 0 && p.weeklyWorkHours == 0, "Layoff left stale job details");
    EmploymentSystem::updateEmployment(p, jobs, rng);
    check(p.employmentStatus == Status::Unemployed, "Zero hiring probability should prevent hiring");

    jobs.monthlyJobFindingProbability = 1;
    for (auto status : {Status::SelfEmployed, Status::Retired, Status::OutsideLaborForce}) {
        p.employmentStatus = status;
        EmploymentSystem::updateEmployment(p, jobs, rng);
        check(p.employmentStatus == status, "Unexpected transition outside wage employment");
    }
}

void testPayrollAndBenefits() {
    auto jobs = fixedLaborForce();
    jobs.monthlyJobLossProbability = 1;
    jobs.monthlyJobFindingProbability = 1;
    jobs.partTimeProbability = 1;
    jobs.partTimeHours = 15;
    jobs.medianHourlyWage = 24;
    jobs.wageLogStdDev = 0;
    PolicyConfig policy;
    policy.ubiEnabled = false;
    policy.unemploymentBenefitsEnabled = true;
    policy.monthlyUnemploymentBenefit = 700;
    policy.incomeTaxRate = 0.25;
    Simulation sim;
    sim.initializePopulation(1, 42, workingAdults(), jobs);
    sim.updatePolicy(policy);
    const Person& p = sim.people().at(0);
    check(p.hourlyWage == 24 && p.weeklyWorkHours == 15, "Initial job ignored employment config");

    // Both transitions are certain, so each step must change status exactly once.
    sim.step();
    check(p.employmentStatus == Status::Unemployed && p.monthlyIncome.governmentTransfers == 700,
          "Layoff should trigger benefits in the same month");
    sim.step();
    check(p.employmentStatus == Status::Employed && p.monthlyIncome.wages == 1560,
          "Rehire should pay 24 * 15 * 52 / 12 immediately");
    check(p.monthlyExpenses.taxes == 390 && p.monthlyIncome.governmentTransfers == 0,
          "Rehire should restore payroll taxes and stop benefits");
    sim.step();
    check(p.monthlyIncome.wages == 0 && p.monthlyExpenses.taxes == 0,
          "Previous wages or taxes carried over after job loss");
}

void testSeededHistory() {
    Simulation sim;
    auto jobs = fixedLaborForce();
    jobs.monthlyJobLossProbability = 0.4;
    jobs.monthlyJobFindingProbability = 0.6;
    auto run = [&](unsigned seed) {
        sim.initializePopulation(64, seed, workingAdults(), jobs);
        std::vector<Status> history;
        for (int month = 0; month < 6; ++month) {
            sim.step();
            for (const auto& p : sim.people()) history.push_back(p.employmentStatus);
        }
        return history;
    };
    const auto first = run(42);
    check(first != run(43), "Employment transitions ignored the seed");
    check(first == run(42), "Reinitialization did not reproduce employment history");
}

void testUnemploymentRate() {
    auto adults = workingAdults();
    adults.initialUnemploymentRate = 0.30;
    auto jobs = fixedLaborForce();
    jobs.monthlyJobLossProbability = 0.01;
    jobs.monthlyJobFindingProbability = 0.25;
    Simulation sim;
    sim.initializePopulation(10000, 42, adults, jobs);
    for (int month = 0; month < 60; ++month) sim.step();
    const auto stats = sim.collectStatistics();
    check(stats.employed + stats.unemployed == 10000, "Labor force size changed");
    // Allow one percentage point, about five standard deviations at this sample size.
    check(std::abs(stats.unemployed / 10000.0 - 0.01 / 0.26) < 0.01,
          "Unemployment did not approach the expected equilibrium");
}
}

int main() {
    testAgeTransitions();
    testBirthday();
    testGraduation();
    testRetirement();
    testParticipation();
    testTransitions();
    testPayrollAndBenefits();
    testSeededHistory();
    testUnemploymentRate();
}

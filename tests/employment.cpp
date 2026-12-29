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

void testTransitions() {
    EmploymentConfig jobs;
    jobs.monthlyJobLossProbability = 0;
    jobs.monthlyJobFindingProbability = 0;
    jobs.medianHourlyWage = 30;
    jobs.wageLogStdDev = 0.5;
    jobs.fullTimeHours = 36;
    std::mt19937 rng(42);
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
    EmploymentConfig jobs;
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
    EmploymentConfig jobs;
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
    EmploymentConfig jobs;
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
    testTransitions();
    testPayrollAndBenefits();
    testSeededHistory();
    testUnemploymentRate();
}

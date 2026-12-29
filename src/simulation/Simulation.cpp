#include "Simulation.hpp"
#include "systems/FiscalSystem.hpp"
#include "systems/EmploymentSystem.hpp"
#include "../generators/PopulationGenerator.hpp"
#include <fstream>

void Simulation::initializePopulation(int populationSize, unsigned int seed, const PopulationConfig& populationConfig, const EmploymentConfig& employmentConfig) {
    employment = employmentConfig;
    rng.seed(seed);
    population = PopulationGenerator::generate(populationSize, seed, populationConfig, employment);
    currentMonth = 0;
    flows = {};
    government = {};
    history.clear();
}

void Simulation::updatePolicy(const PolicyConfig& policy) {
    this->policy = policy;
}

void Simulation::step() {
    FiscalSystem::beginMonth(government);

    flows = {};
    for (Person& p : population) {
        EmploymentSystem::updateEmployment(p, employment, rng);
        EmploymentSystem::calculateWages(p);

        // taxes and benefits stuff
        FiscalSystem::applyPolicies(p, government, policy);
        settleConsumption(p, costs, flows);

        // Accumulate work experience
        if (p.isEmployed()) {
            p.yearsOfExperience += 1.0 / 12.0;
        }

        // Update age (simplified)
        if ((currentMonth + 1) % 12 == 0) {
            p.age++;
        }
    }

    const double previousDebt = government.debt;
    FiscalSystem::settleBudget(government);
    flows.governmentLoansIssued = government.debt - previousDebt;

    currentMonth++;

    history.push_back(collectStatistics());
}

void Simulation::run(int months) {
    for (int i = 0; i < months; i++) {
        step();
    }
}

MonthlyStatistics Simulation::collectStatistics() const {
    MonthlyStatistics s;

    s.month = currentMonth;
    for (const Person& p : population) {
        s.employed += p.isEmployed() ? 1 : 0;
        s.unemployed += p.employmentStatus == EmploymentStatus::Unemployed ? 1 : 0;
        
        s.totalIncome += p.monthlyIncome.total();
        s.totalSavings += p.savings;
        s.totalDebt += p.debt;
    }

    s.totalConsumption = flows.purchasesReceived;

    s.governmentExpenditure = government.totalExpenditure();
    s.governmentDebt = government.debt;
    s.taxRevenue = government.incomeTaxRevenue;

    return s;
}

void Simulation::exportCsv() const {
    std::ofstream file("statistics.csv");

    file << "month,employed,unemployed,total_income,total_consumption,total_savings,total_debt,government_expenditure,government_debt,tax_revenue\n";

    for (const MonthlyStatistics& stats : history) {
        file << stats.month << "," << stats.employed << "," << stats.unemployed << "," << stats.totalIncome << "," << stats.totalConsumption << "," 
                << stats.totalSavings << "," << stats.totalDebt << "," << stats.governmentExpenditure << "," << stats.governmentDebt << "," << stats.taxRevenue << '\n';
    }
}
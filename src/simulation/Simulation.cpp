#include "Simulation.hpp"
#include "systems/FinancialShockSystem.hpp"
#include "systems/EducationSystem.hpp"
#include "systems/FiscalSystem.hpp"
#include "systems/EmploymentSystem.hpp"
#include "../generators/PopulationGenerator.hpp"
#include <fstream>

void Simulation::initializePopulation(int populationSize, unsigned int seed,
            const PopulationConfig& populationConfig, const EmploymentConfig& employmentConfig,
            const EducationConfig& educationConfig, const FinancialShockConfig& shockConfig) {
    shockConfig.validate();
    educationConfig.validate();
    education = educationConfig;
    std::seed_seq educationSeed{seed, 4u};
    educationRng.seed(educationSeed);
    for (double probability : {employmentConfig.monthlyStartSearchingProbability,
                               employmentConfig.monthlyStopSearchingProbability,
                               employmentConfig.monthlyQuitAndLeaveProbability,
                               employmentConfig.monthlyJobLossProbability,
                               employmentConfig.monthlyJobFindingProbability}) {
        if (!(probability >= 0 && probability <= 1))
            throw std::invalid_argument("Monthly employment probability must be in [0, 1]");
    }
    if (!std::isfinite(employmentConfig.retirementSavingsYears) || employmentConfig.retirementSavingsYears < 0)
        throw std::invalid_argument("Retirement savings years must be finite and nonnegative");
    shocks = shockConfig;
    std::seed_seq shockSeed{seed, 5u};
    shockRng.seed(shockSeed);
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
        // Allow at most one employment transition per month.
        const auto previousStatus = p.employmentStatus;
        const double monthlyEssentials = costs.essentials(p.livingStandard).total();
        EmploymentSystem::updateRetirement(p, employment, monthlyEssentials);
        if (p.employmentStatus == previousStatus)
            EmploymentSystem::updateLaborForceParticipation(p, employment, rng);
        if (p.employmentStatus == previousStatus)
            EmploymentSystem::updateEmployment(p, employment, rng);
        EmploymentSystem::calculateWages(p);
    }

    EmploymentSystem::assignIncomeBrackets(population);
    for (Person& p : population) {
        FiscalSystem::applyPolicies(p, government, policy);
        FinancialShockSystem::applyShocks(p, shocks, shockRng);
        settleConsumption(p, costs, flows, EducationSystem::tuition(p, education));

        // Accumulate work experience
        if (p.isEmployed()) {
            p.yearsOfExperience += 1.0 / 12.0;
        }

        EducationSystem::finishMonth(p, education, educationRng);
        if ((currentMonth + 1) % 12 == 0) {
            ++p.age;
            if (p.age == 5) EducationSystem::initializeStudent(p);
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
        if (p.age >= 16 && (p.employmentStatus == EmploymentStatus::OutsideLaborForce ||
                            p.employmentStatus == EmploymentStatus::Retired))
            ++s.outsideLaborForce;
        if (p.employmentStatus == EmploymentStatus::Retired) ++s.retired;
        s.employed += p.isEmployed() ? 1 : 0;
        s.unemployed += p.employmentStatus == EmploymentStatus::Unemployed ? 1 : 0;
        
        s.unexpectedExpenses += p.monthlyExpenses.unexpected;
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

    file << "month,employed,unemployed,total_income,total_consumption,total_savings,total_debt,government_expenditure,government_debt,tax_revenue,outside_labor_force,retired,unexpected_expenses\n";

    for (const MonthlyStatistics& stats : history) {
        file << stats.month << "," << stats.employed << "," << stats.unemployed << "," << stats.totalIncome << "," << stats.totalConsumption << "," 
                << stats.totalSavings << "," << stats.totalDebt << "," << stats.governmentExpenditure << "," << stats.governmentDebt << "," << stats.taxRevenue << "," << stats.outsideLaborForce << "," << stats.retired << "," << stats.unexpectedExpenses << '\n';
    }
}
#include "Simulation.hpp"
#include "systems/HealthcareSystem.hpp"
#include "systems/SocialSecuritySystem.hpp"
#include "generators/HouseholdGenerator.hpp"
#include "systems/HouseholdSystem.hpp"
#include "systems/FinancialShockSystem.hpp"
#include "systems/EducationSystem.hpp"
#include "systems/FiscalSystem.hpp"
#include "systems/EmploymentSystem.hpp"
#include "../generators/PopulationGenerator.hpp"
#include "statistics/StatisticsSystem.hpp"
#include "statistics/StatisticsCsv.hpp"

void Simulation::initializePopulation(int populationSize, unsigned int seed,
            const PopulationConfig& populationConfig, const EmploymentConfig& employmentConfig,
            const EducationConfig& educationConfig, const FinancialShockConfig& shockConfig,
            std::optional<HouseholdConfig> households) {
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
    if (households) {
        ScenarioConfig scenario;
        scenario.population = populationConfig;
        scenario.employment = employment;
        scenario.households = *households;
        auto generated = HouseholdGenerator::generate(populationSize, seed, scenario);
        population = std::move(generated.people);
        homes = std::move(generated.households);
        links = std::move(generated.relationships);
        std::seed_seq supportSeed{seed, 9u};
        supportRng.seed(supportSeed);
    } else {
        population = PopulationGenerator::generate(populationSize, seed, populationConfig, employment);
        homes.clear();
        links.clear();
    }
    householdConfig = std::move(households);
    populationSeed = seed;
    currentMonth = 0;
    flows = {};
    government = {};
    history.clear();
}

void Simulation::updatePolicy(const PolicyConfig& policy) {
    this->policy = policy;
}

void Simulation::step() {
    if (currentMonth == 0 && policy.payroll.enabled)
        SocialSecuritySystem::initialize(population, policy.payroll, employment, populationSeed);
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
    FiscalSystem::applyPolicies(population, links, government, policy, currentMonth % 12 + 1);
    for (Person& p : population) {
        FinancialShockSystem::applyShocks(p, shocks, shockRng);
    }
    if (householdConfig)
        HouseholdSystem::settleMonth(population, homes, links, *householdConfig, costs, education, flows, supportRng, policy.healthcare);
    else
        for (auto& p : population) {
            prepareConsumption(p, costs, EducationSystem::tuition(p, education));
            HealthcareSystem::apply(p, policy.healthcare, flows);
            settlePreparedConsumption(p, flows);
        }
    government.healthcareExpenditure = flows.publicHealthcare;

    for (auto& p : population) {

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
    flows.employerPayroll = government.employerPayroll;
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
    return StatisticsSystem::collect(population, government, flows, currentMonth, homes);
}

void Simulation::exportCsv(const std::filesystem::path& filename) const {
    writeStatisticsCsv(filename, history);
}

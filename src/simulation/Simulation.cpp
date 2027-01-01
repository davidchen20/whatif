#include "Simulation.hpp"
#include "systems/PartnershipSystem.hpp"
#include "KeyedRandom.hpp"
#include "systems/MortalitySystem.hpp"
#include "systems/BirthSystem.hpp"
#include "systems/IndependentLiving.hpp"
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
            std::optional<HouseholdConfig> households, const MortalityConfig& mortalityConfig,
            const BirthConfig& birthConfig, bool enableChildcare) {
    if (enableChildcare && !households) throw std::invalid_argument("Childcare requires households");
    birthConfig.validate();
    if (birthConfig.enabled && !households) throw std::invalid_argument("Births require households");
    mortalityConfig.validate();
    shockConfig.validate();
    educationConfig.validate();
    if (households) {
        ScenarioConfig scenario;
        scenario.population = populationConfig;
        scenario.employment = employmentConfig;
        scenario.households = *households;
        auto generated = HouseholdGenerator::generate(populationSize, seed, scenario);
        population = std::move(generated.people);
        homes = std::move(generated.households);
        links = std::move(generated.relationships);
    } else {
        population = PopulationGenerator::generate(populationSize, seed, populationConfig, employmentConfig);
        homes.clear();
        links.clear();
    }
    nextHomeId = 0;
    for (const auto& home : homes) nextHomeId = std::max(nextHomeId, home.id + 1);
    mortality = mortalityConfig;
    births = birthConfig;
    childcare = enableChildcare;
    education = educationConfig;
    shocks = shockConfig;
    employment = employmentConfig;
    householdConfig = std::move(households);
    populationSeed = seed;
    currentMonth = 0;
    flows = {};
    government = {};
    history.clear();
}

void Simulation::updatePolicy(const PolicyConfig& policy) {
    policy.validate();
    this->policy = policy;
}

void Simulation::step() {
    if (currentMonth == 0 && policy.payroll.enabled)
        SocialSecuritySystem::initialize(population, policy.payroll, employment, populationSeed);
    const KeyedRandom rng(populationSeed, currentMonth + 1);
    FiscalSystem::beginMonth(government);

    flows = {};
    flows.childcareEnabled = childcare;
    for (Person& p : population) {
        if (!p.alive()) continue;
        // Opening residents keep January birthdays. Later arrivals age on their anniversary.
        const int elapsed = currentMonth + 1 - (p.birthMonth ? p.birthMonth : 1);
        if (elapsed > 0 && elapsed % 12 == 0) {
            ++p.age;
            if (p.age == 5) EducationSystem::initializeStudent(p);
        }
    }
    MortalitySystem::settle(population, homes, links, mortality, rng, currentMonth + 1, flows,
                            householdConfig && householdConfig->partnerships.enabled());
    if (births.enabled)
        BirthSystem::settle(population, homes, links, births, householdConfig->support, rng, currentMonth + 1, flows);
    if (householdConfig && householdConfig->independentLiving.enabled)
        IndependentLiving::applyMoves(population, homes, links, nextHomeId, flows);
    if (householdConfig && (householdConfig->monthlyMarriageProbability > 0 || householdConfig->partnerships.enabled()))
        PartnershipSystem::settle(population, homes, links, nextHomeId, *householdConfig, rng, flows);
    government.unclaimedEstates = flows.unclaimedEstates;
    for (Person& p : population) {
        if (!p.alive()) continue;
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
        if (p.alive()) FinancialShockSystem::applyShocks(p, shocks, rng);
    }
    if (householdConfig)
        HouseholdSystem::settleMonth(population, homes, links, *householdConfig, costs, education, flows, rng, policy.healthcare);
    else
        for (auto& p : population) {
            if (!p.alive()) continue;
            prepareConsumption(p, costs, EducationSystem::tuition(p, education));
            HealthcareSystem::apply(p, policy.healthcare, flows);
            settlePreparedConsumption(p, flows);
        }
    government.childcareSubsidy = flows.childcareSubsidy;
    government.publicCare = flows.publicCare;
    government.healthcareExpenditure = flows.publicHealthcare;

    for (auto& p : population) {

        if (!p.alive()) continue;
        // Accumulate work experience
        if (p.isEmployed()) {
            p.yearsOfExperience += 1.0 / 12.0;
        }

        EducationSystem::finishMonth(p, education, rng);
    }

    const double previousDebt = government.debt;
    FiscalSystem::settleBudget(government);
    flows.employerPayroll = government.employerPayroll;
    flows.governmentLoansIssued = government.debt - previousDebt;

    currentMonth++;

    history.push_back(collectStatistics());
}

void Simulation::run(int months) {
    if (months < 0) throw std::invalid_argument("Negative simulation duration");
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

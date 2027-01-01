#include <algorithm>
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
            const BirthConfig& birthConfig, bool enableChildcare, MigrationConfig migration) {
    if (enableChildcare && !households) throw std::invalid_argument("Childcare requires households");
    arrivalProfile = {};
    arrivalProfile.population = populationConfig;
    arrivalProfile.employment = employmentConfig;
    arrivalProfile.migration = migration;
    arrivalProfile.useHouseholds = households.has_value();
    if (households) arrivalProfile.households = *households;
    arrivalProfile.validate();
    if (households && migration.monthlyArrivals)
        HouseholdGenerator::validateSize(migration.monthlyArrivals, arrivalProfile);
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
    migrate(rng);
    flows.childcareEnabled = childcare;
    for (Person& p : population) {
        if (!p.resident()) continue;
        // Opening residents keep January birthdays. Later arrivals age on their anniversary.
        const int elapsed = currentMonth + 1 - std::max({1, p.birthMonth, p.arrivalMonth});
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
        if (!p.resident()) continue;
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
        if (p.resident()) FinancialShockSystem::applyShocks(p, shocks, rng);
    }
    if (householdConfig)
        HouseholdSystem::settleMonth(population, homes, links, *householdConfig, costs, education, flows, rng, policy.healthcare);
    else
        for (auto& p : population) {
            if (!p.resident()) continue;
            prepareConsumption(p, costs, EducationSystem::tuition(p, education));
            HealthcareSystem::apply(p, policy.healthcare, flows);
            settlePreparedConsumption(p, flows);
        }
    government.childcareSubsidy = flows.childcareSubsidy;
    government.publicCare = flows.publicCare;
    government.healthcareExpenditure = flows.publicHealthcare;

    for (auto& p : population) {

        if (!p.resident()) continue;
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

    const auto stats = collectStatistics();
    if (flows.migrationEnabled && stats.population != flows.openingPopulation + flows.births +
            flows.immigrants - flows.deaths - flows.emigrants)
        throw std::logic_error("Monthly population did not reconcile");
    history.push_back(stats);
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

void Simulation::migrate(const KeyedRandom& rng) {
    const auto& config = arrivalProfile.migration;
    if (!config.monthlyArrivals && !config.monthlyEmigrationProbability) return;
    flows.migrationEnabled = true;
    flows.openingPopulation = std::count_if(population.begin(), population.end(),
                                            [](const Person& p) { return p.resident(); });
    auto depart = [&](Person& p) {
        flows.outgoingAssets += p.assets + p.savings;
        flows.outgoingDebt += p.debt;
        ++flows.emigrants;
        p.monthlyIncome = {};
        p.monthlyExpenses = {};
        p.earnings.employeeTax = p.earnings.monthlyBenefit = 0;
        p.publicHealthcare = p.outOfPocketHealthcare = p.healthcareWageTax = 0;
        p.householdTransfer = p.netSupport = 0;
        p.emigrationMonth = currentMonth + 1;
    };
    auto selected = [&](int id) {
        return rng.uniform(id, RandomEvent::Emigrate) < config.monthlyEmigrationProbability;
    };
    if (householdConfig) {
        std::erase_if(homes, [&](const Household& home) {
            if (!selected(home.id)) return false;
            for (int id : home.memberIds) depart(population.at(id));
            flows.outgoingAssets += home.sharedSavings;
            flows.outgoingDebt += home.sharedDebt;
            return true;
        });
        std::erase_if(links, [&](const Relationship& link) {
            return !population.at(link.personId).resident() || !population.at(link.relatedPersonId).resident();
        });
    } else {
        for (auto& p : population)
            if (p.resident() && selected(p.id)) depart(p);
    }
    if (!config.monthlyArrivals) return;
    unsigned seed = static_cast<unsigned>(rng.uniform(0, RandomEvent::ArrivalSeed) * 4294967296.0);
    HouseholdPopulation batch;
    if (householdConfig) batch = HouseholdGenerator::generate(config.monthlyArrivals, seed, arrivalProfile);
    else batch.people = PopulationGenerator::generate(config.monthlyArrivals, seed, arrivalProfile.population, employment);
    const int offset = population.size();
    for (auto& p : batch.people) {
        p.id += offset;
        for (int& parent : p.parentIds) parent += offset;
        p.arrivalMonth = currentMonth + 1;
        flows.incomingAssets += p.assets + p.savings;
        flows.incomingDebt += p.debt;
    }
    if (policy.payroll.enabled) SocialSecuritySystem::initialize(batch.people, policy.payroll, employment, populationSeed);
    flows.immigrants = batch.people.size();
    population.insert(population.end(), batch.people.begin(), batch.people.end());
    for (auto& home : batch.households) {
        home.id = nextHomeId++;
        for (int& id : home.memberIds) id += offset;
        for (auto& bill : home.sharedExpenses) {
            for (int& id : bill.participantIds) id += offset;
            if (bill.providerId) *bill.providerId += offset;
        }
        flows.incomingAssets += home.sharedSavings;
        flows.incomingDebt += home.sharedDebt;
        homes.push_back(std::move(home));
    }
    for (auto link : batch.relationships) {
        link.personId += offset;
        link.relatedPersonId += offset;
        links.push_back(link);
    }
}

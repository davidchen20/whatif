#include "PopulationGenerator.hpp"
#include "systems/EducationSystem.hpp"

#include <cmath>
#include <random>
#include <stdexcept>

namespace {
void validateDistribution(double rate, double median, double spread) {
    if (!(rate >= 0 && rate <= 1) || !std::isfinite(median) || median <= 0 ||
        !std::isfinite(spread) || spread < 0) {
        throw std::invalid_argument("Expected rate in [0,1], positive median and nonnegative log spread");
    }
}

template <std::size_t N>
void validateWeights(const std::array<double, N>& weights) {
    double total = 0;
    for (double weight : weights) {
        if (weight < 0) throw std::invalid_argument("Negative population weight");
        total += weight;
    }
    if (!std::isfinite(total) || total <= 0)
        throw std::invalid_argument("Weights must have a finite positive sum");
}

EducationLevel educationFor(int age, int category) {
    using E = EducationLevel;
    constexpr E levels[] = {E::Primary, E::SomeHighSchool, E::HighSchool, E::Vocational,
                            E::Associate, E::Bachelor, E::Master, E::Doctorate};
    constexpr int minimumAge[] = {11, 15, 18, 19, 20, 22, 24, 25};
    while (category >= 0 && age < minimumAge[category]) --category;
    return category < 0 ? E::None : levels[category];
}
}

std::vector<Person> PopulationGenerator::generate(int size, unsigned int seed, const PopulationConfig& populationConfig, const EmploymentConfig& employmentConfig) {
    return generateProfiles(size, seed, populationConfig, employmentConfig, {});
}

std::vector<Person> PopulationGenerator::generateProfiles(int size, unsigned seed,
        const PopulationConfig& populationConfig, const EmploymentConfig& employmentConfig,
        const std::vector<Profile>& profiles) {
    for (const auto& [level, effects] : employmentConfig.educationEffects) {
        if (!std::isfinite(effects.startingWage) || effects.startingWage <= 0 ||
            !std::isfinite(effects.jobFinding) || effects.jobFinding < 0 ||
            !std::isfinite(effects.jobLoss) || effects.jobLoss < 0)
            throw std::invalid_argument("Invalid education employment multiplier");
    }
    if (size < 0) throw std::invalid_argument("Negative population size");
    validateDistribution(populationConfig.financialAccountOwnershipRate, populationConfig.medianFinancialBalance,
                    populationConfig.savingsLogStdDev);
    validateDistribution(populationConfig.unsecuredDebtRate, populationConfig.medianUnsecuredDebt, populationConfig.debtLogStdDev);
    validateWeights(populationConfig.ageWeights);
    validateWeights(populationConfig.educationWeights);
    validateDistribution(employmentConfig.partTimeProbability, employmentConfig.medianHourlyWage, employmentConfig.wageLogStdDev);
    if (populationConfig.maxAge < 80 || !(populationConfig.initialLaborForceParticipation >= 0 && populationConfig.initialLaborForceParticipation <= 1)
        || !(populationConfig.initialUnemploymentRate >= 0 && populationConfig.initialUnemploymentRate <= 1)
        || !(employmentConfig.partTimeHours > 0 && employmentConfig.partTimeHours <= employmentConfig.fullTimeHours
             && employmentConfig.fullTimeHours <= 168))
        throw std::invalid_argument("Invalid age, labor rate or weekly hours");

    std::vector<Person> population(size);
    std::seed_seq demographicSeed{seed, 2u};
    std::mt19937 demographics(demographicSeed);
    std::discrete_distribution<int> ageBand(populationConfig.ageWeights.begin(), populationConfig.ageWeights.end());
    std::discrete_distribution<int> schooling(populationConfig.educationWeights.begin(), populationConfig.educationWeights.end());
    std::seed_seq jobSeed{seed, 3u};
    std::mt19937 jobs(jobSeed);
    std::normal_distribution<double> wageShock;

    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> real_dist(0., 1.);

    // Keep the original behavioral draws stable across financial scenarios.
    std::seed_seq balanceSeed{seed, 1u};
    std::mt19937 balances(balanceSeed);
    std::normal_distribution<double> normal;
    auto drawBalance = [&](double rate, double median, double spread) {
        // Always draw both values so changing one rate preserves other draws.
        const bool holder = real_dist(balances) < rate;
        const double z = normal(balances);
        if (!holder) return 0.0;
        const double amount = median * std::exp(spread * z);
        if (!std::isfinite(amount) || amount == 0)
            throw std::range_error("Balance outside representable range");
        return amount;
    };

    std::vector<double> shocks(profiles.size());
    std::vector<int> qualifications(profiles.size());
    std::seed_seq matchSeed{seed, 8u};
    std::mt19937 matches(matchSeed);
    for (int i = 0; i < size; i++) {
        Person& p = population[i];

        p.id = i;
        if (profiles.empty()) {
            const int start = 10 * ageBand(demographics);
            p.age = std::uniform_int_distribution<int>(start, start == 80 ? populationConfig.maxAge : start + 9)(demographics);
            p.education = educationFor(p.age, schooling(demographics));
        } else {
            const auto& profile = profiles[i];
            p.age = profile.age;
            qualifications[i] = schooling(demographics);
            if (real_dist(matches) < profile.educationMatch)
                qualifications[i] = qualifications.at(profile.reference);
            p.education = educationFor(p.age, qualifications[i]);
        }
        EducationSystem::initializeStudent(p);

        // Draw for everyone so employment changes do not shift later agents' draws.
        const bool participates = real_dist(jobs) < populationConfig.initialLaborForceParticipation;
        const bool unemployed = real_dist(jobs) < populationConfig.initialUnemploymentRate;
        const bool partTime = real_dist(jobs) < employmentConfig.partTimeProbability;
        double shock = wageShock(jobs);
        if (!profiles.empty()) {
            const double r = profiles[i].wageCorrelation;
            if (r > 0) shock = r * shocks.at(profiles[i].reference) + std::sqrt(1 - r*r) * shock;
            shocks[i] = shock;
        }
        if (p.age >= 16 && participates) {
            if (unemployed) {
                p.employmentStatus = EmploymentStatus::Unemployed;
            } else {
                EmploymentSystem::hire(p, employmentConfig, partTime, shock);
            }
        }

        if (profiles.empty() || profiles[i].drawBalances) {
            p.savings = drawBalance(populationConfig.financialAccountOwnershipRate,
                                    populationConfig.medianFinancialBalance, populationConfig.savingsLogStdDev);
            p.debt = drawBalance(populationConfig.unsecuredDebtRate,
                                 populationConfig.medianUnsecuredDebt, populationConfig.debtLogStdDev);
        }
        if (p.age < 18) p.savings = p.debt = 0;
        p.behavioralCharacteristics.propensityToConsume = real_dist(gen);
        p.behavioralCharacteristics.riskTolerance = real_dist(gen);
        p.behavioralCharacteristics.mobility = real_dist(gen);
    }

    EmploymentSystem::assignIncomeBrackets(population);
    for (auto& p : population) p.livingStandard = p.incomeBracket;
    return population;
}

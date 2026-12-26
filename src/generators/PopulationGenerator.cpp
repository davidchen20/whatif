#include "PopulationGenerator.hpp"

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

std::vector<Person> PopulationGenerator::generate(int size, unsigned int seed, const PopulationConfig& config) {
    if (size < 0) throw std::invalid_argument("Negative population size");
    validateDistribution(config.financialAccountOwnershipRate, config.medianFinancialBalance,
                    config.savingsLogStdDev);
    validateDistribution(config.unsecuredDebtRate, config.medianUnsecuredDebt, config.debtLogStdDev);
    validateWeights(config.ageWeights);
    validateWeights(config.educationWeights);
    validateDistribution(config.partTimeProbability, config.medianHourlyWage, config.wageLogStdDev);
    if (config.maxAge < 80 || !(config.laborForceParticipation >= 0 && config.laborForceParticipation <= 1)
        || !(config.unemploymentRate >= 0 && config.unemploymentRate <= 1)
        || !(config.partTimeHours > 0 && config.partTimeHours <= config.fullTimeHours
             && config.fullTimeHours <= 168))
        throw std::invalid_argument("Invalid age, labor rate or weekly hours");

    std::vector<Person> population(size);
    std::seed_seq demographicSeed{seed, 2u};
    std::mt19937 demographics(demographicSeed);
    std::discrete_distribution<int> ageBand(config.ageWeights.begin(), config.ageWeights.end());
    std::discrete_distribution<int> schooling(config.educationWeights.begin(), config.educationWeights.end());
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

    for (int i = 0; i < size; i++) {
        Person& p = population[i];

        p.id = i;
        const int start = 10 * ageBand(demographics);
        p.age = std::uniform_int_distribution<int>(start, start == 80 ? config.maxAge : start + 9)(demographics);
        p.education = educationFor(p.age, schooling(demographics));
        p.isStudent = p.age >= 5 && p.age < 18;

        // Draw for everyone so employment changes do not shift later agents' draws.
        const bool participates = real_dist(jobs) < config.laborForceParticipation;
        const bool unemployed = real_dist(jobs) < config.unemploymentRate;
        const bool partTime = real_dist(jobs) < config.partTimeProbability;
        const double shock = wageShock(jobs);
        if (p.age >= 16 && participates) {
            p.employmentStatus = unemployed ? EmploymentStatus::Unemployed : EmploymentStatus::Employed;
            if (!unemployed) {
                p.weeklyWorkHours = partTime ? config.partTimeHours : config.fullTimeHours;
                p.hourlyWage = config.medianHourlyWage * std::exp(config.wageLogStdDev * shock);
                if (!std::isfinite(p.hourlyWage) || p.hourlyWage == 0)
                    throw std::range_error("Wage outside representable range");
            }
        }

        p.savings = drawBalance(config.financialAccountOwnershipRate,
                                config.medianFinancialBalance, config.savingsLogStdDev);
        p.debt = drawBalance(config.unsecuredDebtRate,
                             config.medianUnsecuredDebt, config.debtLogStdDev);
        if (p.age < 18) p.savings = p.debt = 0;
        p.behavioralCharacteristics.propensityToConsume = real_dist(gen);
        p.behavioralCharacteristics.riskTolerance = real_dist(gen);
        p.behavioralCharacteristics.mobility = real_dist(gen);
    }

    return population;
}

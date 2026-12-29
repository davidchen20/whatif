#include "EmploymentSystem.hpp"
#include <algorithm>
#include <utility>

namespace {
double monthlyWages(const Person& p) {
    return p.employmentStatus == EmploymentStatus::Employed
        ? p.hourlyWage * p.weeklyWorkHours * (52.0 / 12.0) : 0.0;
}

void leaveJob(Person& person, EmploymentStatus nextStatus) {
    person.employmentStatus = nextStatus;
    person.hourlyWage = 0.0;
    person.weeklyWorkHours = 0.0;
    person.employerId = -1;
}
}

void EmploymentSystem::updateRetirement(Person& person, const EmploymentConfig& config,
                                        double monthlyEssentials) {
    if (!person.isEmployed() || person.debt != 0 || person.savings <= 0 ||
        config.retirementSavingsYears == 0) return;

    const double target = monthlyEssentials * 12 * config.retirementSavingsYears;
    if (person.savings >= target)
        leaveJob(person, EmploymentStatus::Retired);
}

void EmploymentSystem::updateLaborForceParticipation(
    Person& person, const EmploymentConfig& config, std::mt19937& rng) {
    if (person.age < 16) return;

    auto occurs = [&](double probability) {
        return probability > 0 && std::bernoulli_distribution(probability)(rng);
    };
    switch (person.employmentStatus) {
        case EmploymentStatus::OutsideLaborForce:
            if (occurs(config.monthlyStartSearchingProbability))
                person.employmentStatus = EmploymentStatus::Unemployed;
            break;
        case EmploymentStatus::Unemployed:
            if (occurs(config.monthlyStopSearchingProbability))
                person.employmentStatus = EmploymentStatus::OutsideLaborForce;
            break;
        case EmploymentStatus::Employed:
            if (occurs(config.monthlyQuitAndLeaveProbability))
                leaveJob(person, EmploymentStatus::OutsideLaborForce);
            break;
        case EmploymentStatus::SelfEmployed:
        case EmploymentStatus::Retired:
            break;
    }
}

void EmploymentSystem::updateEmployment(Person& person, const EmploymentConfig& config, std::mt19937& rng) {
    const auto effects = config.effectsFor(person.education);
    std::uniform_real_distribution<double> chance(0.0, 1.0);

    if (person.employmentStatus == EmploymentStatus::Employed) {
        if (chance(rng) < config.monthlyJobLossProbability * effects.jobLoss) layOff(person);
    } else if (person.employmentStatus == EmploymentStatus::Unemployed) {
        if (chance(rng) < config.monthlyJobFindingProbability * effects.jobFinding) {
            std::normal_distribution<double> wageShock;

            bool partTime = chance(rng) < config.partTimeProbability;
            double shock = wageShock(rng);

            hire(person, config, partTime, shock);
        }
    }
}

void EmploymentSystem::calculateWages(Person& person) {
    person.monthlyIncome.wages = monthlyWages(person);
}

void EmploymentSystem::assignIncomeBrackets(std::vector<Person>& population) {
    // Rank a separate list so population order and the simulation's random draws stay stable.
    std::vector<std::pair<double, std::size_t>> ranked;
    ranked.reserve(population.size());
    for (std::size_t i = 0; i < population.size(); ++i) {
        const double earnings = monthlyWages(population[i]);
        if (earnings > 0) ranked.emplace_back(earnings, i);
        else population[i].incomeBracket = IncomeBracket::LowIncome;
    }
    std::sort(ranked.begin(), ranked.end());
    for (std::size_t first = 0; first < ranked.size();) {
        std::size_t end = first + 1;
        while (end < ranked.size() && ranked[end].first == ranked[first].first) ++end;

        // Use the midpoint of the tied group's percentile interval.
        const double rank = (first + end) / (2.0 * ranked.size());
        const auto bracket = rank < 1.0 / 3 ? IncomeBracket::LowIncome
                           : rank > 2.0 / 3 ? IncomeBracket::HighIncome
                                           : IncomeBracket::MiddleIncome;
        for (auto i = first; i < end; ++i) population[ranked[i].second].incomeBracket = bracket;
        first = end;
    }
}

void EmploymentSystem::hire(Person& person, const EmploymentConfig& config, bool partTime, double shock) {
    double wage = config.medianHourlyWage * config.effectsFor(person.education).startingWage
                * std::exp(config.wageLogStdDev * shock);

    if (!std::isfinite(wage) || wage <= 0)
        throw std::range_error("Wage outside representable range");

    person.employmentStatus = EmploymentStatus::Employed;
    person.hourlyWage = wage;
    person.weeklyWorkHours = partTime ? config.partTimeHours : config.fullTimeHours;
}

void EmploymentSystem::layOff(Person& person) {
    leaveJob(person, EmploymentStatus::Unemployed);
}
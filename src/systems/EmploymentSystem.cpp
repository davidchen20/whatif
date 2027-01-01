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
    Person& person, const EmploymentConfig& config, const KeyedRandom& rng) {
    if (person.age < 16) return;

    auto occurs = [&](RandomEvent event, double probability) {
        return probability > 0 && rng.uniform(person.id, event) < probability;
    };
    const auto end = config.transitionsByAge.upper_bound(person.age);
    if (end != config.transitionsByAge.begin()) {
        const auto& rates = std::prev(end)->second;
        if (person.employmentStatus == EmploymentStatus::OutsideLaborForce) {
            const double u = rng.uniform(person.id, RandomEvent::LaborEntry);
            if (u < rates.directHire) {
                hire(person, config, occurs(RandomEvent::PartTime, config.partTimeProbability),
                     rng.normal(person.id, RandomEvent::Wage));
            } else if (u < rates.directHire + rates.startSearch) {
                person.employmentStatus = EmploymentStatus::Unemployed;
            }
        } else if (person.isEmployed() || person.employmentStatus == EmploymentStatus::Unemployed) {
            if (occurs(RandomEvent::Retirement, rates.retire))
                leaveJob(person, EmploymentStatus::Retired);
            else if (occurs(person.isEmployed() ? RandomEvent::Quit : RandomEvent::StopSearch, rates.leave))
                leaveJob(person, EmploymentStatus::OutsideLaborForce);
        }
        return;
    }
    switch (person.employmentStatus) {
        case EmploymentStatus::OutsideLaborForce:
            if (occurs(RandomEvent::StartSearch, config.monthlyStartSearchingProbability))
                person.employmentStatus = EmploymentStatus::Unemployed;
            break;
        case EmploymentStatus::Unemployed:
            if (occurs(RandomEvent::StopSearch, config.monthlyStopSearchingProbability))
                person.employmentStatus = EmploymentStatus::OutsideLaborForce;
            break;
        case EmploymentStatus::Employed:
            if (occurs(RandomEvent::Quit, config.monthlyQuitAndLeaveProbability))
                leaveJob(person, EmploymentStatus::OutsideLaborForce);
            break;
        case EmploymentStatus::SelfEmployed:
        case EmploymentStatus::Retired:
            break;
    }
}

void EmploymentSystem::updateEmployment(Person& person, const EmploymentConfig& config, const KeyedRandom& rng) {
    const auto effects = config.effectsFor(person.education);

    if (person.employmentStatus == EmploymentStatus::Employed) {
        if (rng.uniform(person.id, RandomEvent::JobLoss) < config.monthlyJobLossProbability * effects.jobLoss) layOff(person);
    } else if (person.employmentStatus == EmploymentStatus::Unemployed) {
        if (rng.uniform(person.id, RandomEvent::JobOffer) < config.monthlyJobFindingProbability * effects.jobFinding) {
            bool partTime = rng.uniform(person.id, RandomEvent::PartTime) < config.partTimeProbability;
            double shock = rng.normal(person.id, RandomEvent::Wage);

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
        if (!population[i].resident()) continue;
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
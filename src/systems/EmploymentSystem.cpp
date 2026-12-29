#include "EmploymentSystem.hpp"

namespace {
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
    // Calculate employment income
    if (person.employmentStatus == EmploymentStatus::Employed) {
        person.monthlyIncome.wages =
            person.hourlyWage * person.weeklyWorkHours * (52.0 / 12.0);
    } else {
        person.monthlyIncome.wages = 0.0;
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
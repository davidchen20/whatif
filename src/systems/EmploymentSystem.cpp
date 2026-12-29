#include "EmploymentSystem.hpp"

void EmploymentSystem::updateEmployment(Person& person, const EmploymentConfig& config, std::mt19937& rng) {
    std::uniform_real_distribution<double> chance(0.0, 1.0);

    if (person.employmentStatus == EmploymentStatus::Employed) {
        if (chance(rng) < config.monthlyJobLossProbability) layOff(person);
    } else if (person.employmentStatus == EmploymentStatus::Unemployed) {
        if (chance(rng) < config.monthlyJobFindingProbability) {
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
    double wage = config.medianHourlyWage * std::exp(config.wageLogStdDev * shock);

    if (!std::isfinite(wage) || wage <= 0)
        throw std::range_error("Wage outside representable range");

    person.employmentStatus = EmploymentStatus::Employed;
    person.hourlyWage = wage;
    person.weeklyWorkHours = partTime ? config.partTimeHours : config.fullTimeHours;
}

void EmploymentSystem::layOff(Person& person) {
    person.employmentStatus = EmploymentStatus::Unemployed;
    person.hourlyWage = 0.0;
    person.weeklyWorkHours = 0.0;
    person.employerId = -1;
}
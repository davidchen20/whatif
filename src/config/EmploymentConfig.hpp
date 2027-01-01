#pragma once

#include "agents/Person.hpp"
#include <map>

struct EducationEffects {
    double startingWage = 1;
    double jobFinding = 1;
    double jobLoss = 1;
};

struct EmploymentConfig {
    // Multipliers indexed by completed qualification. Missing levels are neutral.
    std::map<EducationLevel, EducationEffects> educationEffects;
    EducationEffects effectsFor(EducationLevel level) const {
        auto it = educationEffects.find(level);
        return it == educationEffects.end() ? EducationEffects{} : it->second;
    }

    double monthlyJobLossProbability = 0.01;
    double monthlyJobFindingProbability = 0.25;

    // Illustrative monthly probabilities, checked before job loss or hiring.
    double monthlyStartSearchingProbability = 0.005;
    double monthlyStopSearchingProbability = 0.02;
    double monthlyQuitAndLeaveProbability = 0.002;

    // Debt-free workers retire with this many years of essential expenses saved.
    // Set to zero to disable retirement.
    double retirementSavingsYears = 25;

    // Hourly wages
    double medianHourlyWage = 24.51;
    double wageLogStdDev = 0.56;

    // Working Hours
    double partTimeProbability = 0.169;
    double fullTimeHours = 40.0;
    double partTimeHours = 20.0;
    void validate() const;
};
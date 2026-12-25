#pragma once

#include <array>

struct PopulationConfig {
    // Starting weights and labor parameters are provisional. See docs/person-model.md.
    int maxAge = 100;
    std::array<double, 9> ageWeights = {
        0.11, // 0-9
        0.13, // 10-19
        0.13, // 20-29
        0.14, // 30-39
        0.13, // 40-49
        0.12, // 50-59
        0.12, // 60-69
        0.08, // 70-79
        0.04, // 80+
    };

    // Education (ages 25+)
    std::array<double, 8> educationWeights = {
        0.035, // none through 8th grade (None and Primary)
        0.051, // 9th-12th grade no diploma (SomeHighSchool)
        0.279, // high school grad/GED (HighSchool)
        0.14, // some college, no degree (Vocational)
        0.109, // associate degree (Associate)
        0.237, // bachelors degree (Bachelor)
        0.113, // masters degree (Master)
        0.036, // doctoral degree and professional degree (Doctorate)
    };

    // Employment (ages 16+)
    double laborForceParticipation = 0.618;
    double unemploymentRate = 0.04;

    // Hourly wages
    double medianHourlyWage = 24.51;
    double wageLogStdDev = 0.56;

    // Working Hours
    double partTimeProbability = 0.169;
    double fullTimeHours = 40.0;
    double partTimeHours = 20.0;

    // Census 2023 household proxies. Both log standard deviations are synthetic.
    double financialAccountOwnershipRate = 0.96;
    double medianFinancialBalance = 10080.0;
    double savingsLogStdDev = 1.5;

    double unsecuredDebtRate = 0.554;
    double medianUnsecuredDebt = 10000.0;
    double debtLogStdDev = 1.2;
};

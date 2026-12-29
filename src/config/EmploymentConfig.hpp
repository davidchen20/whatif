#pragma once

struct EmploymentConfig {
    double monthlyJobLossProbability = 0.01;
    double monthlyJobFindingProbability = 0.25;
    // unemployment rate will approach \frac{p_loss}{p_loss + p_finding}

     // Hourly wages
    double medianHourlyWage = 24.51;
    double wageLogStdDev = 0.56;

    // Working Hours
    double partTimeProbability = 0.169;
    double fullTimeHours = 40.0;
    double partTimeHours = 20.0;
};
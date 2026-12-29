#pragma once

struct MonthlyStatistics {
    int month = 0;
    
    int employed = 0;
    int unemployed = 0;
    int outsideLaborForce = 0; // Ages 16+, including retirees

    int retired = 0;

    double totalIncome = 0.0;
    double unexpectedExpenses = 0.0; // Included in totalConsumption
    double totalConsumption = 0.0;
    double totalSavings = 0.0;
    double totalDebt = 0.0;

    double governmentExpenditure = 0.0;
    double governmentDebt = 0.0;
    double taxRevenue = 0.0;
};
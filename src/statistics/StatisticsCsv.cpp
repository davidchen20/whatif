#include "StatisticsCsv.hpp"
#include <fstream>
#include <iomanip>

void writeStatisticsCsv(const std::filesystem::path& filename,
                        const std::vector<MonthlyStatistics>& history) {
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(filename);
    file << std::setprecision(15);
    file << "month,employed,unemployed,total_income,"
            "total_consumption,total_savings,total_debt,government_expenditure,"
            "government_debt,tax_revenue,outside_labor_force,retired,"
            "unexpected_expenses,population,students,unemployment_rate,"
            "labor_force_participation_rate,disposable_income,mean_income,median_income,"
            "gini_coefficient,mean_savings,median_savings,mean_debt,"
            "median_debt,median_net_worth,share_in_debt,savings_rate,"
            "budget_balance,unemployment_expenditure,ubi_expenditure\n";

    for (const auto& row : history) {
        file << row.month << ',' << row.employed << ',' << row.unemployed
             << ',' << row.totalIncome << ',' << row.totalConsumption << ',' << row.totalSavings
             << ',' << row.totalDebt << ',' << row.governmentExpenditure << ',' << row.governmentDebt
             << ',' << row.taxRevenue << ',' << row.outsideLaborForce << ',' << row.retired
             << ',' << row.unexpectedExpenses << ',' << row.population << ',' << row.students
             << ',' << row.unemploymentRate << ',' << row.laborForceParticipationRate << ',' << row.disposableIncome
             << ',' << row.meanIncome << ',' << row.medianIncome << ',' << row.giniCoefficient
             << ',' << row.meanSavings << ',' << row.medianSavings << ',' << row.meanDebt
             << ',' << row.medianDebt << ',' << row.medianNetWorth << ',' << row.shareInDebt
             << ',' << row.savingsRate << ',' << row.budgetBalance << ',' << row.unemploymentExpenditure
             << ',' << row.ubiExpenditure
             << '\n';
    }
    file.close();
}

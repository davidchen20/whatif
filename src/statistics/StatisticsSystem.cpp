#include "StatisticsSystem.hpp"
#include <algorithm>
#include <numeric>

namespace {
double ratio(double numerator, double denominator) {
    return denominator == 0 ? 0 : numerator / denominator;
}

// Only scratch buffers are reordered. The population stays in simulation order.
double median(std::vector<double>& values) {
    if (values.empty()) return 0;
    auto mid = values.begin() + values.size() / 2;
    std::nth_element(values.begin(), mid, values.end());
    if (values.size() % 2) return *mid;
    return std::midpoint(*std::max_element(values.begin(), mid), *mid);
}

// For ascending incomes, accumulate each income's distance from all lower incomes.
double incomeGini(std::vector<double>& incomes) {
    std::sort(incomes.begin(), incomes.end());
    long double sum = 0, differences = 0;
    for (std::size_t i = 0; i < incomes.size(); ++i) {
        const long double income = incomes[i];
        differences += income * i - sum;
        sum += income;
    }
    return sum == 0 ? 0 : static_cast<double>(differences / (incomes.size() * sum));
}
}

MonthlyStatistics StatisticsSystem::collect(const std::vector<Person>& population,
                                            const Government& government,
                                            const MonthlyFlows& flows, int month) {
    MonthlyStatistics s;
    s.month = month;
    s.population = static_cast<int>(population.size());
    std::vector<double> incomes, savings, debts, wealth;
    for (auto* values : {&incomes, &savings, &debts, &wealth}) values->reserve(population.size());
    int borrowers = 0;
    for (const Person& p : population) {
        if (p.isEmployed()) ++s.employed;
        if (p.employmentStatus == EmploymentStatus::Unemployed) ++s.unemployed;
        if (p.employmentStatus == EmploymentStatus::Retired) ++s.retired;
        if (p.age >= 16 && (p.employmentStatus == EmploymentStatus::OutsideLaborForce ||
                            p.employmentStatus == EmploymentStatus::Retired))
            ++s.outsideLaborForce;
        if (p.isStudent) ++s.students;
        if (p.debt > 0) ++borrowers;

        const double income = p.monthlyIncome.total();
        incomes.push_back(income);
        savings.push_back(p.savings);
        debts.push_back(p.debt);
        wealth.push_back(p.netWorth());
        s.totalIncome += income;
        s.disposableIncome += income - p.monthlyExpenses.taxes;
        s.unexpectedExpenses += p.monthlyExpenses.unexpected;
        s.totalSavings += p.savings;
        s.totalDebt += p.debt;
    }

    const int laborForce = s.employed + s.unemployed;
    s.unemploymentRate = ratio(s.unemployed, laborForce);
    s.laborForceParticipationRate = ratio(laborForce, laborForce + s.outsideLaborForce);
    s.shareInDebt = ratio(borrowers, s.population);
    s.meanIncome = ratio(s.totalIncome, s.population);
    s.meanSavings = ratio(s.totalSavings, s.population);
    s.meanDebt = ratio(s.totalDebt, s.population);
    s.giniCoefficient = incomeGini(incomes);
    if (!incomes.empty())
        s.medianIncome = std::midpoint(incomes[(incomes.size() - 1) / 2], incomes[incomes.size() / 2]);
    s.medianSavings = median(savings);
    s.medianDebt = median(debts);
    s.medianNetWorth = median(wealth);
    s.totalConsumption = flows.purchasesReceived;
    s.savingsRate = ratio(s.disposableIncome - s.totalConsumption, s.disposableIncome);

    s.governmentExpenditure = government.totalExpenditure();
    s.governmentDebt = government.debt;
    s.taxRevenue = government.totalRevenue();
    s.budgetBalance = government.budgetBalance();
    s.unemploymentExpenditure = government.unemploymentExpenditure;
    s.ubiExpenditure = government.ubiExpenditure;
    return s;
}

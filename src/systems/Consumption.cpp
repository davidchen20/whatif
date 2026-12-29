#include "Consumption.hpp"
#include "PersonalFinanceSystem.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

void LivingCosts::validate() const {
    for (double amount : {housing, food, transportation, healthcare, studentEducation}) {
        if (!std::isfinite(amount) || amount < 0)
            throw std::invalid_argument("Monthly living costs must be finite and nonnegative");
    }
}

void settleConsumption(Person& p, const LivingCosts& costs, MonthlyFlows& flows, double tuition) {
    auto& expenses = p.monthlyExpenses;
    // Taxes are already calculated.
    const bool adult = p.age >= 18;
    expenses.housing = adult ? costs.housing : 0;
    expenses.food = adult ? costs.food : 0;
    expenses.transportation = adult ? costs.transportation : 0;
    expenses.healthcare = adult ? costs.healthcare : 0;
    expenses.education = tuition + (adult && p.isStudent ? costs.studentEducation : 0);
    expenses.discretionary = 0;
    expenses.debtPayments = 0;
    double surplus = std::max(0.0, p.cashFlow());
    expenses.debtPayments = PersonalFinanceSystem::repayDebt(p, surplus);
    surplus -= expenses.debtPayments;
    expenses.discretionary = surplus * std::clamp(
        p.behavioralCharacteristics.propensityToConsume, 0.0, 1.0);

    const double remaining = p.savings + p.cashFlow();
    const double borrowed = std::max(0.0, -remaining);
    p.savings = std::max(0.0, remaining);
    p.debt += borrowed;

    // Taxes and transfers stay between people and the modeled government.
    flows.incomePaid += p.monthlyIncome.wages + p.monthlyIncome.investmentIncome
                      + p.monthlyIncome.other;
    flows.purchasesReceived += expenses.housing + expenses.food + expenses.transportation
                            + expenses.healthcare + expenses.education + expenses.discretionary;
    flows.loansIssued += borrowed;
    flows.loanRepayments += expenses.debtPayments;
}
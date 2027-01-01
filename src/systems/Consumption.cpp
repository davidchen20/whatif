#include "Consumption.hpp"
#include "PersonalFinanceSystem.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

void LivingCosts::validate() const {
    if (monthsPerLivingStandardChange < 1)
        throw std::invalid_argument("Living standard adjustment interval must be positive");
    auto validateAmount = [](double amount) {
        if (!std::isfinite(amount) || amount < 0)
            throw std::invalid_argument("Monthly living costs must be finite and nonnegative");
    };
    for (const auto* category : {&housing, &utilities, &food, &transportation, &healthcare})
        for (double amount : *category) validateAmount(amount);
    validateAmount(studentEducation);
}

IndividualExpenses LivingCosts::essentials(IncomeBracket bracket) const {
    const auto i = static_cast<std::size_t>(bracket);
    if (i >= housing.size()) throw std::invalid_argument("Invalid income bracket");
    return {.housing = housing.at(i), .utilities = utilities.at(i), .food = food.at(i),
            .transportation = transportation.at(i), .healthcare = healthcare.at(i)};
}

namespace {
void adjustLivingStandard(Person& p, int monthsPerStep) {
    if (p.incomeBracket == p.livingStandard) {
        p.adjustmentMonths = 0;
        return;
    }
    const int direction = p.incomeBracket > p.livingStandard ? 1 : -1;
    if (p.adjustmentMonths * direction < 0) p.adjustmentMonths = 0;
    p.adjustmentMonths += direction;
    if (std::abs(p.adjustmentMonths) >= monthsPerStep) {
        p.livingStandard = static_cast<IncomeBracket>(static_cast<int>(p.livingStandard) + direction);
        p.adjustmentMonths = 0;
    }
}
}

void settleConsumption(Person& p, const LivingCosts& costs, MonthlyFlows& flows, double tuition) {
    prepareConsumption(p, costs, tuition);
    settlePreparedConsumption(p, flows);
}

void prepareConsumption(Person& p, const LivingCosts& costs, double tuition) {
    p.netSupport = 0;
    p.householdTransfer = 0;
    auto& expenses = p.monthlyExpenses;
    // Preserve this month's taxes and shocks when clearing previous spending.
    const double unexpected = expenses.unexpected;
    const double taxes = expenses.taxes;
    const bool adult = p.age >= 18;
    adjustLivingStandard(p, costs.monthsPerLivingStandardChange);
    expenses = adult ? costs.essentials(p.livingStandard) : IndividualExpenses{};
    expenses.taxes = taxes;
    expenses.unexpected = unexpected;
    expenses.education = tuition + (adult && p.isStudent ? costs.studentEducation : 0);
}

void settlePreparedConsumption(Person& p, MonthlyFlows& flows) {
    auto& expenses = p.monthlyExpenses;
    double surplus = std::max(0.0, p.cashFlow());
    const double payment = PersonalFinanceSystem::repayDebt(p, surplus);
    expenses.debtPayments += payment;
    surplus -= payment;
    expenses.discretionary = surplus * std::clamp(
        p.behavioralCharacteristics.propensityToConsume, 0.0, 1.0);

    const double remaining = p.savings + p.cashFlow();
    const double borrowed = std::max(0.0, -remaining);
    p.savings = std::max(0.0, remaining);
    p.debt += borrowed;

    // Taxes and transfers stay between people and the modeled government.
    flows.incomePaid += p.monthlyIncome.wages + p.monthlyIncome.investmentIncome
                      + p.monthlyIncome.other;
    flows.purchasesReceived += expenses.housing + expenses.utilities + expenses.food + expenses.transportation
                            + expenses.healthcare + expenses.education + expenses.discretionary
                            + expenses.unexpected + expenses.dependentCare;
    flows.loansIssued += borrowed;
    flows.loanRepayments += expenses.debtPayments;
}
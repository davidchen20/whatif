#include "HealthcareSystem.hpp"

void HealthcareSystem::apply(Person& p, const HealthcareConfig& policy, MonthlyFlows& flows) {
    auto& expenses = p.monthlyExpenses;
    const bool eligible = policy.model == HealthcareModel::Universal ||
        (policy.model == HealthcareModel::Medicare && p.age >= policy.eligibilityAge);
    const double share = eligible ? policy.publicShare : 0;
    const double routine = expenses.healthcare * share;
    const double shock = p.medicalShock * share;
    p.publicHealthcare = routine + shock;
    expenses.healthcare -= routine;
    expenses.unexpected -= shock;
    p.outOfPocketHealthcare = expenses.healthcare + (p.medicalShock - shock);
    flows.publicHealthcare += p.publicHealthcare;
    flows.outOfPocketHealthcare += p.outOfPocketHealthcare;
    if (eligible && share > 0) ++flows.coveredPeople;
}

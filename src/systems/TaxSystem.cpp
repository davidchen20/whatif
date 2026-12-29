#include "TaxSystem.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

TaxBreakdown TaxSystem::calculateTaxes(double income, FilingStatus status,
                                       const PolicyConfig& policy) {
    if (!std::isfinite(income)) throw std::invalid_argument("Invalid annual income");
    if (policy.tax.model == IncomeTaxModel::Flat) {
        const double rate = policy.incomeTaxRate;
        if (!(rate >= 0 && rate <= 1)) throw std::invalid_argument("Invalid flat tax rate");
        return {income, income * rate, rate, income == 0 ? 0 : rate};
    }

    const auto& schedule = status == FilingStatus::MarriedJoint ? policy.tax.joint : policy.tax.single;
    if (!std::isfinite(schedule.standardDeduction) || schedule.standardDeduction < 0 ||
        schedule.brackets.front().lowerBound != 0)
        throw std::invalid_argument("Invalid tax deduction or first bracket");
    TaxBreakdown result;
    result.taxableIncome = std::max(0., income - schedule.standardDeduction);
    double previous = -1;
    for (auto [lower, rate] : schedule.brackets) {
        if (!std::isfinite(lower) || lower <= previous || !(rate >= 0 && rate <= 1))
            throw std::invalid_argument("Invalid tax bracket");
        previous = lower;
        if (result.taxableIncome <= lower) continue;
        // Add only the rate increment on dollars above this threshold.
        result.incomeTax += (result.taxableIncome - lower) * (rate - result.marginalRate);
        result.marginalRate = rate;
    }
    if (income > 0) result.effectiveRate = result.incomeTax / income;
    return result;
}

double TaxSystem::accruedTax(double income, int month, FilingStatus status, const PolicyConfig& policy) {
    if (month < 1 || month > 12) throw std::invalid_argument("Invalid tax month");
    const double fraction = month / 12.;
    return calculateTaxes(income / fraction, status, policy).incomeTax * fraction;
}

PayrollTaxes TaxSystem::payrollTaxes(double wages, double prior, const PayrollConfig& config) {
    if (!config.enabled) return {};
    if (!(wages >= 0 && prior >= 0 && std::isfinite(wages + prior)))
        throw std::invalid_argument("Invalid payroll wages");
    const double covered = std::clamp(config.wageBase - prior, 0., wages);
    const double additional = std::clamp(prior + wages - config.withholdingThreshold, 0., wages);
    return {covered * config.socialSecurityRate, wages * config.medicareRate,
            additional * config.additionalMedicareRate};
}

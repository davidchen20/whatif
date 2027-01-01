#include "ScenarioConfig.hpp"
#include <cmath>
#include <stdexcept>
#include <string>

namespace {
void probability(const char* field, double value) {
    if (!(value >= 0 && value <= 1))
        throw std::invalid_argument(std::string(field) + " must be in [0, 1]");
}

void amount(const char* field, double value, bool positive = false) {
    if (!std::isfinite(value) || value < 0 || (positive && value == 0))
        throw std::invalid_argument(std::string(field) +
            (positive ? " must be finite and positive" : " must be finite and nonnegative"));
}

void weights(const char* field, const auto& values) {
    double sum = 0;
    for (double value : values) {
        amount(field, value);
        sum += value;
    }
    amount(field, sum, true);
}
}

void PopulationConfig::validate() const {
    if (maxAge < 80) throw std::invalid_argument("population.maxAge must be at least 80");
    weights("population.ageWeights", ageWeights);
    weights("population.educationWeights", educationWeights);
    probability("population.initialLaborForceParticipation", initialLaborForceParticipation);
    for (auto [age, rate] : participationByAge) {
        if (age < 16) throw std::invalid_argument("participationByAge starts at age 16 or later");
        probability("population.participationByAge", rate);
    }
    probability("population.initialUnemploymentRate", initialUnemploymentRate);
    probability("population.financialAccountOwnershipRate", financialAccountOwnershipRate);
    probability("population.unsecuredDebtRate", unsecuredDebtRate);
    amount("population.medianFinancialBalance", medianFinancialBalance, true);
    amount("population.medianUnsecuredDebt", medianUnsecuredDebt, true);
    amount("population.savingsLogStdDev", savingsLogStdDev);
    amount("population.debtLogStdDev", debtLogStdDev);
}

void EmploymentConfig::validate() const {
    probability("employment.monthlyStartSearchingProbability", monthlyStartSearchingProbability);
    probability("employment.monthlyStopSearchingProbability", monthlyStopSearchingProbability);
    probability("employment.monthlyQuitAndLeaveProbability", monthlyQuitAndLeaveProbability);
    probability("employment.monthlyJobLossProbability", monthlyJobLossProbability);
    probability("employment.monthlyJobFindingProbability", monthlyJobFindingProbability);
    probability("employment.partTimeProbability", partTimeProbability);
    amount("employment.retirementSavingsYears", retirementSavingsYears);
    amount("employment.medianHourlyWage", medianHourlyWage, true);
    amount("employment.wageLogStdDev", wageLogStdDev);
    if (!(0 < partTimeHours && partTimeHours <= fullTimeHours && fullTimeHours <= 168))
        throw std::invalid_argument("employment requires 0 < partTimeHours <= fullTimeHours <= 168");
    for (const auto& [age, rates] : transitionsByAge) {
        if (age < 16) throw std::invalid_argument("transitionsByAge starts at age 16 or later");
        probability("transitionsByAge.directHire", rates.directHire);
        probability("transitionsByAge.startSearch", rates.startSearch);
        probability("transitionsByAge.totalEntry", rates.directHire + rates.startSearch);
        probability("transitionsByAge.leave", rates.leave);
        probability("transitionsByAge.retire", rates.retire);
    }
    for (const auto& [level, effects] : educationEffects) {
        if (level < EducationLevel::None || level > EducationLevel::Professional)
            throw std::invalid_argument("Unknown employment.educationEffects level");
        amount("employment.educationEffects.startingWage", effects.startingWage, true);
        amount("employment.educationEffects.jobFinding", effects.jobFinding);
        amount("employment.educationEffects.jobLoss", effects.jobLoss);
        probability("employment adjusted job finding probability", monthlyJobFindingProbability * effects.jobFinding);
        probability("employment adjusted job loss probability", monthlyJobLossProbability * effects.jobLoss);
    }
}

void PayrollConfig::validate() const {
    probability("payroll.socialSecurityRate", socialSecurityRate);
    probability("payroll.medicareRate", medicareRate);
    probability("payroll.additionalMedicareRate", additionalMedicareRate);
    probability("payroll.priorWorkProbability", priorWorkProbability);
    amount("payroll.wageBase", wageBase, true);
    amount("payroll.earningsPerCredit", earningsPerCredit, true);
    amount("payroll.withholdingThreshold", withholdingThreshold, true);
    if (claimAge < 1) throw std::invalid_argument("payroll.claimAge must be positive");
}

void TaxSchedule::validate() const {
    amount("standardDeduction", standardDeduction);
    if (brackets.front().lowerBound != 0)
        throw std::invalid_argument("first bracket must start at zero");
    double previous = -1;
    for (auto [lower, rate] : brackets) {
        if (!std::isfinite(lower) || lower <= previous)
            throw std::invalid_argument("bracket thresholds must be finite and strictly increasing");
        probability("bracket rate", rate);
        previous = lower;
    }
}

void PolicyConfig::validate() const {
    probability("policy.incomeTaxRate", incomeTaxRate);
    amount("policy.monthlyUBI", monthlyUBI);
    amount("policy.monthlyUnemploymentBenefit", monthlyUnemploymentBenefit);
    if (tax.model != IncomeTaxModel::Flat && tax.model != IncomeTaxModel::Federal2026)
        throw std::invalid_argument("Unknown policy.tax.model");
    if (tax.model == IncomeTaxModel::Federal2026) {
        for (auto schedule : {&tax.single, &tax.joint}) {
            try {
                schedule->validate();
            } catch (const std::invalid_argument& error) {
                const char* label = schedule == &tax.single ? "tax.single: " : "tax.joint: ";
                throw std::invalid_argument(std::string(label) + error.what());
            }
        }
    }
    if (payroll.enabled) payroll.validate();
    healthcare.validate();
}

void BirthConfig::validate() const {
    probability("births.annualProbability", annualProbability);
}

void IndependentLivingConfig::validate() const {
    probability("independentLiving.moveOutProbability", moveOutProbability);
    probability("independentLiving.studentMultiplier", studentMultiplier);
    probability("independentLiving.returnProbability", returnProbability);
}

void PartnershipConfig::validate() const {
    probability("partnerships.matchingProbability", matchingProbability);
    probability("partnerships.separationProbability", separationProbability);
    probability("partnerships.divorceProbability", divorceProbability);
}

void ScenarioConfig::validate() const {
    if (households.partnerships.enabled() && !useHouseholds)
        throw std::invalid_argument("Partnership transitions require households");
    if (migration.monthlyArrivals < 0) throw std::invalid_argument("Negative monthly arrivals");
    probability("migration.monthlyEmigrationProbability", migration.monthlyEmigrationProbability);
    births.validate();
    if (births.enabled && !useHouseholds)
        throw std::invalid_argument("Births require households");
    if (households.monthlyMarriageProbability != 0 && !useHouseholds)
        throw std::invalid_argument("Marriage transitions require households");
    if (households.independentLiving.enabled && !useHouseholds)
        throw std::invalid_argument("Independent living requires households");
    if (childcare && !useHouseholds)
        throw std::invalid_argument("Childcare requires households");
    mortality.validate();
    population.validate();
    employment.validate();
    education.validate();
    shocks.validate();
    costs.validate();
    policy.validate();
    if (useHouseholds) households.validate();
}

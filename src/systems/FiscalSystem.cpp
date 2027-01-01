#include "FiscalSystem.hpp"
#include "TaxSystem.hpp"
#include "SocialSecuritySystem.hpp"
#include <algorithm>
#include <stdexcept>
#include <vector>

void FiscalSystem::beginMonth(Government& government) {
    government.childcareSubsidy = 0;
    government.unclaimedEstates = government.publicCare = 0;
    government.incomeTaxRevenue = 0.0;
    government.socialSecurityRevenue = government.medicareRevenue = government.employerPayroll = 0;
    government.socialSecurityExpenditure = 0;
    government.beneficiaries = 0;
    government.healthcareExpenditure = government.healthcareWageTax = 0;
    government.unemploymentExpenditure = 0.0;
    government.ubiExpenditure = 0.0;
}

namespace {
double applyBenefits(Person& person, Government& government, const PolicyConfig& policy) {
    auto& income = person.monthlyIncome;
    income.governmentTransfers = 0;
    if (policy.ubiEnabled && person.age >= 18) {
        income.governmentTransfers += policy.monthlyUBI;
        government.ubiExpenditure += policy.monthlyUBI;
    }
    double benefit = 0;
    if (policy.unemploymentBenefitsEnabled && person.employmentStatus == EmploymentStatus::Unemployed) {
        benefit = policy.monthlyUnemploymentBenefit;
        income.governmentTransfers += benefit;
        government.unemploymentExpenditure += benefit;
    }
    return benefit;
}

void collect(Person& person, Government& government, double accrued) {
    // A falling annual income estimate can refund earlier withholding.
    const double incomeTax = accrued - person.yearToDateTax;
    person.monthlyExpenses.taxes = incomeTax + person.earnings.employeeTax + person.healthcareWageTax;
    government.incomeTaxRevenue += incomeTax;
    person.yearToDateTax = accrued;
}
}

void FiscalSystem::applyPolicies(Person& person, Government& government, const PolicyConfig& policy) {
    applyPolicies(std::span<Person>(&person, 1), {}, government, policy, 1);
}

void FiscalSystem::applyPolicies(std::span<Person> people, std::span<const Relationship> links,
                                 Government& government, const PolicyConfig& policy, int month) {
    policy.healthcare.validate();
    const bool flat = policy.tax.model == IncomeTaxModel::Flat;
    for (auto& p : people) {
        if (!p.resident()) continue;
        const double benefits = applyBenefits(p, government, policy);
        p.healthcareWageTax = p.monthlyIncome.wages * policy.healthcare.wageTaxRate;
        government.healthcareWageTax += p.healthcareWageTax;
        p.earnings.employeeTax = 0;
        if (policy.payroll.enabled) {
            auto taxes = TaxSystem::payrollTaxes(p.monthlyIncome.wages,
                month == 1 ? 0 : p.earnings.yearWages, policy.payroll);
            p.earnings.employeeTax = taxes.employee();
            government.socialSecurityRevenue += 2 * taxes.socialSecurity;
            government.medicareRevenue += 2 * taxes.medicare + taxes.additionalMedicare;
            government.employerPayroll += taxes.employer();
            SocialSecuritySystem::recordMonth(p, policy.payroll, month);
            p.monthlyIncome.governmentTransfers += p.earnings.monthlyBenefit;
            government.socialSecurityExpenditure += p.earnings.monthlyBenefit;
            if (p.earnings.monthlyBenefit > 0) ++government.beneficiaries;
        } else {
            p.earnings.monthlyBenefit = 0;
        }
        const double ordinary = p.monthlyIncome.wages + p.monthlyIncome.investmentIncome;
        if (flat || month == 1) p.yearToDateIncome = p.yearToDateTax = 0;
        if (flat) {
            collect(p, government, TaxSystem::calculateTaxes(ordinary, FilingStatus::Single, policy).incomeTax);
        } else {
            p.yearToDateIncome += ordinary + benefits;
        }
    }
    if (flat) return;

    std::vector<bool> filed(people.size());
    for (const auto& link : links) {
        if (link.type != RelationshipType::Spouse || link.personId > link.relatedPersonId) continue;
        int i = link.personId, j = link.relatedPersonId;
        if (i < 0 || i == j || j >= static_cast<int>(people.size()) || filed[i] || filed[j])
            throw std::invalid_argument("Invalid joint tax return");
        auto& a = people[i];
        auto& b = people[j];
        const double income = a.yearToDateIncome + b.yearToDateIncome;
        const double tax = TaxSystem::accruedTax(income, month, FilingStatus::MarriedJoint, policy);
        const double share = income > 0 ? std::clamp(a.yearToDateIncome / income, 0., 1.) : 0;
        collect(a, government, tax * share);
        collect(b, government, tax - tax * share);
        filed[i] = filed[j] = true;
    }
    for (size_t i = 0; i < people.size(); ++i)
        if (people[i].resident() && !filed[i])
            collect(people[i], government, TaxSystem::accruedTax(
                people[i].yearToDateIncome, month, FilingStatus::Single, policy));
}

void FiscalSystem::settleBudget(Government& government) {
    double balance = government.budgetBalance();

    government.treasury += balance;
    
    if (government.treasury < 0.0) {
        // settle the budget with a loan
        government.debt += -government.treasury;
        government.treasury = 0;
    }
}
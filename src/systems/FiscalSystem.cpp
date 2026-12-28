#include "FiscalSystem.hpp"

void FiscalSystem::beginMonth(Government& government) {
    government.incomeTaxRevenue = 0.0;
    government.unemploymentExpenditure = 0.0;
    government.ubiExpenditure = 0.0;
}

void FiscalSystem::applyPolicies(Person& person, Government& government, const PolicyConfig& policy) {
    // calculate taxes
    double taxableIncome = person.monthlyIncome.wages + person.monthlyIncome.investmentIncome;
    double collectedIncomeTax = taxableIncome * policy.incomeTaxRate;
    person.monthlyExpenses.taxes = collectedIncomeTax;
    person.monthlyIncome.governmentTransfers = 0;

    // add to income tax revenue
    government.incomeTaxRevenue += collectedIncomeTax;

    // ubi stuff
    if (policy.ubiEnabled && person.age >= 18) {
        person.monthlyIncome.governmentTransfers += policy.monthlyUBI;
        government.ubiExpenditure += policy.monthlyUBI;
    }   

    // unemployment stuff
    if (policy.unemploymentBenefitsEnabled && person.employmentStatus == EmploymentStatus::Unemployed) {
        person.monthlyIncome.governmentTransfers += policy.monthlyUnemploymentBenefit;
        government.unemploymentExpenditure += policy.monthlyUnemploymentBenefit;
    }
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
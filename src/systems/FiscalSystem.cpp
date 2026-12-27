#include "FiscalSystem.hpp"

void FiscalSystem::apply(Person& person, Government& government, const PolicyConfig& policy) {
    // calculate taxes
    double collectedIncomeTax = person.monthlyIncome.total() * policy.incomeTaxRate;
    person.monthlyExpenses.taxes += collectedIncomeTax;

    
}
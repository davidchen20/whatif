#pragma once

#include "agents/Person.hpp"

// Synthetic monthly costs per adult, in dollars.
struct LivingCosts {
    double housing = 900;
    double food = 300;
    double transportation = 150;
    double healthcare = 100;
    double studentEducation = 0;

    void validate() const;
};

// Flows between people or government and the external sector during one month.
struct MonthlyFlows {
    double incomePaid = 0;
    double governmentLoansIssued = 0;
    double purchasesReceived = 0;
    double loansIssued = 0;
    double loanRepayments = 0;

    double externalCashChange() const {
        return purchasesReceived + loanRepayments - incomePaid - loansIssued - governmentLoansIssued;
    }
};

void settleConsumption(Person& person, const LivingCosts& costs, MonthlyFlows& flows, double tuition = 0);

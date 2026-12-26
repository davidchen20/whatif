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

// Flows between people and the external sector during one month.
struct MonthlyFlows {
    double incomePaid = 0;
    double taxesReceived = 0;
    double purchasesReceived = 0;
    double loansIssued = 0;

    double externalCashChange() const {
        return taxesReceived + purchasesReceived - incomePaid - loansIssued;
    }
};

void settleConsumption(Person& person, const LivingCosts& costs, MonthlyFlows& flows);

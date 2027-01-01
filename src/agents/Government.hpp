#pragma once

struct Government {
    double unclaimedEstates = 0, publicCare = 0;
    double treasury = 0.0;
    double debt = 0.0;

    // monthly revenue
    double incomeTaxRevenue = 0.0;

    double socialSecurityRevenue = 0;
    double medicareRevenue = 0;
    double employerPayroll = 0; // Already included in the two revenue totals

    double healthcareWageTax = 0;
    double childcareSubsidy = 0;
    double healthcareExpenditure = 0;
    double socialSecurityExpenditure = 0;
    int beneficiaries = 0;
    // monthly expenditures
    double unemploymentExpenditure = 0.0;
    double ubiExpenditure = 0.0;
    
    double totalRevenue() const {
        return incomeTaxRevenue + socialSecurityRevenue + medicareRevenue + healthcareWageTax;
    }

    double totalExpenditure() const {
        return publicCare + unemploymentExpenditure + ubiExpenditure + socialSecurityExpenditure + healthcareExpenditure + childcareSubsidy;
    }

    double budgetBalance() const {
        return totalRevenue() + unclaimedEstates - totalExpenditure();
    }
};
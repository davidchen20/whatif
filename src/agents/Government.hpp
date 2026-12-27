#pragma once

struct Government {
    double treasury = 0.0;
    double debt = 0.0;

    // monthly revenue
    double incomeTaxRevenue = 0.0;

    // monthly expenditures
    double unemploymentExpenditure = 0.0;
    double ubiExpenditure = 0.0;
    
    double totalRevenue() const {
        return incomeTaxRevenue;
    }

    double totalExpenditure() const {
        return unemploymentExpenditure + ubiExpenditure;
    }

    double budgetBalance() const {
        return totalRevenue() - totalExpenditure();
    }
};
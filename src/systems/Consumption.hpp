#pragma once

#include "agents/Person.hpp"
#include <array>

// Synthetic monthly costs per adult, in dollars.
struct LivingCosts {
    std::array<double, 3> housing = {
        700, // low
        1400, // mid
        3000, // high
    };

    std::array<double, 3> food = {
        250, // low
        400, // mid
        700, // high
    };

    std::array<double, 3> transportation = {
        100, // low
        350, // mid
        800, // high
    };

    std::array<double, 3> healthcare = {
        100, // low
        150, // mid
        300, // high
    };

    double studentEducation = 0;
    int monthsPerLivingStandardChange = 3;

    std::array<double, 3> utilities{};

    void validate() const;
    IndividualExpenses essentials(IncomeBracket bracket) const;
};

// Flows between people or government and the external sector during one month.
struct MonthlyFlows {
    bool migrationEnabled = false;
    int openingPopulation = 0, immigrants = 0, emigrants = 0;
    double incomingAssets = 0, outgoingAssets = 0, incomingDebt = 0, outgoingDebt = 0;

    bool partnershipsEnabled = false;
    int cohabitations = 0, separations = 0, divorces = 0;
    bool marriagesEnabled = false;
    int marriages = 0;
    bool independentLivingEnabled = false;
    int departures = 0, returnsHome = 0;
    bool childcareEnabled = false;
    double childcare = 0, schoolExpenses = 0, otherCare = 0, childcareSubsidy = 0;
    bool birthsEnabled = false;
    int births = 0;
    bool mortalityEnabled = false;
    int deaths = 0;
    double estateRepayments = 0, debtWrittenOff = 0, inherited = 0;
    double unclaimedEstates = 0, estateAssetSales = 0, publicCare = 0;
    double incomePaid = 0;
    double employerPayroll = 0;
    double publicHealthcare = 0;
    double outOfPocketHealthcare = 0;
    int coveredPeople = 0;
    double governmentLoansIssued = 0;
    double purchasesReceived = 0;
    double loansIssued = 0;
    double loanRepayments = 0;

    double housingCostsAvoided = 0; // Comparison with individual housing charges.
    double supportPaid = 0; // Internal transfers, counted once.

    double externalCashChange() const {
        return purchasesReceived - estateAssetSales + publicHealthcare + childcareSubsidy + loanRepayments - incomePaid - employerPayroll - loansIssued - governmentLoansIssued;
    }
};

void prepareConsumption(Person&, const LivingCosts&, double tuition);
void settlePreparedConsumption(Person&, MonthlyFlows&);
void settleConsumption(Person& person, const LivingCosts& costs, MonthlyFlows& flows, double tuition = 0);

#pragma once

struct MonthlyStatistics {
    int startingResidents = 0;
    double startingResidentIncome = 0;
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
    int month = 0;

    int employed = 0;
    int unemployed = 0;
    int outsideLaborForce = 0; // Ages 16+, including retirees

    int retired = 0;

    double totalIncome = 0.0;
    double unexpectedExpenses = 0.0; // Included in totalConsumption
    double totalConsumption = 0.0;
    double totalSavings = 0.0;
    double totalDebt = 0.0;

    double governmentExpenditure = 0.0;
    double governmentDebt = 0.0;
    double healthcareExpenditure = 0;
    double outOfPocketHealthcare = 0;
    double healthcareWageTax = 0;
    int coveredPeople = 0;
    double incomeTaxRevenue = 0;
    double socialSecurityRevenue = 0;
    double medicareRevenue = 0;
    double employerPayroll = 0;
    double socialSecurityExpenditure = 0;
    int beneficiaries = 0;
    double taxRevenue = 0.0;

    int children = 0, livingNewbornCohort = 0;
    double newBorrowing = 0;
    int population = 0;
    int students = 0;
    double unemploymentRate = 0;
    double laborForceParticipationRate = 0;
    double disposableIncome = 0;
    double meanIncome = 0;
    double medianIncome = 0;
    double giniCoefficient = 0;
    double meanSavings = 0;
    double medianSavings = 0;
    double meanDebt = 0;
    double medianDebt = 0;
    double medianNetWorth = 0;
    double adultMedianNetWorth = 0;
    double shareNegativeNetWorth = 0;
    double adultEssentialsShortfallRate = 0;
    double shareInDebt = 0;
    double savingsRate = 0;
    double budgetBalance = 0;
    double unemploymentExpenditure = 0;
    double ubiExpenditure = 0;

    int households = 0;
    double meanHouseholdSize = 0;
    double medianHouseholdNetWorth = 0;
    double householdEssentialsShortfallRate = 0;
    double adultShortfallAfterSupportRate = 0;
    double housingCostsAvoided = 0;
    double supportPaid = 0;
    double jointSavings = 0;
    double jointDebt = 0;
};

#include "StatisticsCsv.hpp"
#include <fstream>
#include <iomanip>

void writeStatisticsCsv(const std::filesystem::path& filename,
                        const std::vector<MonthlyStatistics>& history, bool study) {
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(filename);
    file << std::setprecision(15);
    file << "month,employed,unemployed,total_income,"
            "total_consumption,total_savings,total_debt,government_expenditure,"
            "government_debt,tax_revenue,outside_labor_force,retired,"
            "unexpected_expenses,population,students,unemployment_rate,"
            "labor_force_participation_rate,disposable_income,mean_income,median_income,"
            "gini_coefficient,mean_savings,median_savings,mean_debt,"
            "median_debt,median_net_worth,share_in_debt,savings_rate,"
            "budget_balance,unemployment_expenditure,ubi_expenditure,"
            "adult_median_net_worth,share_negative_net_worth,adult_essentials_shortfall_rate";
    const bool households = !history.empty() && history.front().households > 0;
    if (households)
        file << ",households,mean_household_size,median_household_net_worth,"
                "household_essentials_shortfall_rate,adult_shortfall_after_support_rate,"
                "housing_costs_avoided,support_paid,joint_savings,joint_debt";
    file << ",income_tax_revenue,social_security_revenue,medicare_revenue,employer_payroll,"
            "social_security_expenditure,beneficiaries,social_security_balance,"
            "covered_people,public_healthcare,out_of_pocket_healthcare,healthcare_wage_tax,"
            "healthcare_funding_balance,total_healthcare";
    const bool partnerships = !history.empty() && history.front().partnershipsEnabled;
    const bool marriages = !history.empty() && history.front().marriagesEnabled;
    const bool moves = !history.empty() && history.front().independentLivingEnabled;
    const bool childcare = !history.empty() && history.front().childcareEnabled;
    const bool births = !history.empty() && history.front().birthsEnabled;
    const bool mortality = !history.empty() && history.front().mortalityEnabled;
    const bool migration = !history.empty() && history.front().migrationEnabled;
    if (migration) file << ",opening_population,immigrants,emigrants,incoming_assets,outgoing_assets,incoming_debt,outgoing_debt,starting_cohort_residents,starting_cohort_resident_income";
    if (births || study || migration) file << ",births";
    if (births || study) file << ",children,living_newborn_cohort,new_borrowing";
    if (births || study || mortality || migration) file << ",deaths";
    if (mortality)
        file << ",estate_repayments,debt_written_off,inheritance,unclaimed_estates,estate_asset_sales,public_care";
    if (partnerships) file << ",cohabitations,separations,divorces";
    if (marriages) file << ",marriages";
    if (moves) file << ",departures,returns_home";
    if (childcare) file << ",childcare,school_expenses,other_care,childcare_subsidy";
    file << '\n';

    for (const auto& row : history) {
        file << row.month << ',' << row.employed << ',' << row.unemployed
             << ',' << row.totalIncome << ',' << row.totalConsumption << ',' << row.totalSavings
             << ',' << row.totalDebt << ',' << row.governmentExpenditure << ',' << row.governmentDebt
             << ',' << row.taxRevenue << ',' << row.outsideLaborForce << ',' << row.retired
             << ',' << row.unexpectedExpenses << ',' << row.population << ',' << row.students
             << ',' << row.unemploymentRate << ',' << row.laborForceParticipationRate << ',' << row.disposableIncome
             << ',' << row.meanIncome << ',' << row.medianIncome << ',' << row.giniCoefficient
             << ',' << row.meanSavings << ',' << row.medianSavings << ',' << row.meanDebt
             << ',' << row.medianDebt << ',' << row.medianNetWorth << ',' << row.shareInDebt
             << ',' << row.savingsRate << ',' << row.budgetBalance << ',' << row.unemploymentExpenditure
             << ',' << row.ubiExpenditure << ',' << row.adultMedianNetWorth
             << ',' << row.shareNegativeNetWorth << ',' << row.adultEssentialsShortfallRate;
        if (households)
            file << ',' << row.households << ',' << row.meanHouseholdSize
                 << ',' << row.medianHouseholdNetWorth << ',' << row.householdEssentialsShortfallRate
                 << ',' << row.adultShortfallAfterSupportRate << ',' << row.housingCostsAvoided
                 << ',' << row.supportPaid << ',' << row.jointSavings << ',' << row.jointDebt;
        file << ',' << row.incomeTaxRevenue << ',' << row.socialSecurityRevenue
             << ',' << row.medicareRevenue << ',' << row.employerPayroll
             << ',' << row.socialSecurityExpenditure << ',' << row.beneficiaries
             << ',' << row.socialSecurityRevenue - row.socialSecurityExpenditure
             << ',' << row.coveredPeople << ',' << row.healthcareExpenditure
             << ',' << row.outOfPocketHealthcare << ',' << row.healthcareWageTax
             << ',' << row.medicareRevenue + row.healthcareWageTax - row.healthcareExpenditure
             << ',' << row.healthcareExpenditure + row.outOfPocketHealthcare;
        if (migration) file << ',' << row.openingPopulation << ',' << row.immigrants << ',' << row.emigrants
                            << ',' << row.incomingAssets << ',' << row.outgoingAssets << ',' << row.incomingDebt
                            << ',' << row.outgoingDebt << ',' << row.startingResidents << ',' << row.startingResidentIncome;
        if (births || study || migration) file << ',' << row.births;
        if (births || study)
            file << ',' << row.children << ',' << row.livingNewbornCohort << ',' << row.newBorrowing;
        if (births || study || mortality || migration) file << ',' << row.deaths;
        if (mortality)
            file << ',' << row.estateRepayments << ',' << row.debtWrittenOff
                 << ',' << row.inherited << ',' << row.unclaimedEstates << ',' << row.estateAssetSales
                 << ',' << row.publicCare;
        if (partnerships) file << ',' << row.cohabitations << ',' << row.separations << ',' << row.divorces;
        if (marriages) file << ',' << row.marriages;
        if (moves) file << ',' << row.departures << ',' << row.returnsHome;
        if (childcare)
            file << ',' << row.childcare << ',' << row.schoolExpenses
                 << ',' << row.otherCare << ',' << row.childcareSubsidy;
        file << '\n';
    }
    file.close();
}

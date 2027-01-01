#pragma once
#include "EarningsRecord.hpp"
#include <array>
#include <vector>

enum class EducationLevel {
    None,
    Primary,
    SomeHighSchool,
    HighSchool,
    Vocational,
    Associate,
    Bachelor,
    Master,
    Doctorate,
    Professional
};

enum class IncomeBracket : int {
    LowIncome = 0,
    MiddleIncome = 1,
    HighIncome = 2
};

enum class EmploymentStatus {
    Employed,
    Unemployed,
    SelfEmployed,
    Retired,
    OutsideLaborForce
};

struct IndividualExpenses {
    double housing = 0.0;
    double utilities = 0.0;
    double food = 0.0;
    double transportation = 0.0;
    double healthcare = 0.0;
    double education = 0.0;
    double discretionary = 0.0;
    double debtPayments = 0.0;
    double taxes = 0.0;
    double unexpected = 0.0;
    double dependentCare = 0; // Net of direct provider subsidies.

    double essentials() const {
        return housing + utilities + food + transportation + healthcare + dependentCare;
    }

    double total() const {
        return housing + utilities + food + transportation + healthcare
             + education + discretionary + debtPayments + taxes + unexpected + dependentCare;
    }
};

struct Income {
    double wages = 0.0;
    double investmentIncome = 0.0;
    double governmentTransfers = 0.0;
    double other = 0.0;

    double total() const {
        return wages + investmentIncome + governmentTransfers + other;
    }
};

struct BehavioralCharacteristics {
    double propensityToConsume = 0.5; // Fraction of disposable income typically spent.
    double riskTolerance = 0.5;       // Willingness to take financial or career risks.
    double mobility = 0.5;            // Willingness to relocate for opportunities.
    double propensityToRepayDebt = 0.4; // Fraction of surplus income typically spent to repay debt
};

struct ResidenceHistory {
    std::array<double, 3> takeHome{};
    int samples = 0;
    int nextSample = 0;
    int shortMonths = 0;
    bool movedOut = false;
    std::vector<int> fundingParents; // Pledged income for the pending departure.
    enum class Move { None, Leave, Return } pending = Move::None;
};

struct Person {
    int id = -1;
    std::vector<int> parentIds; // Known parents, retained after death or a change of household.
    int birthMonth = 0; // One-based for births during a run, zero for the opening cohort.
    int arrivalMonth = 0, emigrationMonth = 0;
    bool resident() const { return alive() && emigrationMonth == 0; }
    int deathMonth = 0;
    bool alive() const { return deathMonth == 0; }
    bool publicCare = false;
    ResidenceHistory residence;

    // Finances
    IncomeBracket incomeBracket = IncomeBracket::MiddleIncome;
    IncomeBracket livingStandard = IncomeBracket::MiddleIncome;
    int adjustmentMonths = 0; // Positive for upward pressure, negative for downward.
    double assets = 0.0;
    double savings = 0.0;
    double debt = 0.0;

    double netSupport = 0; // Person-to-person support only, included in householdTransfer.
    double householdTransfer = 0; // Net internal support and joint account transfers this month.
    double medicalShock = 0; // Gross medical component of unexpected expenses.
    double publicHealthcare = 0;
    double outOfPocketHealthcare = 0; // Patient liability before household sharing.
    double healthcareWageTax = 0;
    EarningsRecord earnings;
    double yearToDateIncome = 0; // Progressive federal tax base before deductions.
    double yearToDateTax = 0;
    Income monthlyIncome;
    IndividualExpenses monthlyExpenses;

    // Personal characteristics
    int age = 18;
    EducationLevel education = EducationLevel::None;
    bool isStudent = false;
    EducationLevel pursuingEducation = EducationLevel::None;
    int monthsInProgram = 0;
    double yearsOfExperience = 0.0;

    BehavioralCharacteristics behavioralCharacteristics;

    double skill = 0.0;
    double health = 1.0;
    double wellbeing = 0.0;

    // Employment
    EmploymentStatus employmentStatus = EmploymentStatus::OutsideLaborForce;
    int employerId = -1;
    double hourlyWage = 0.0;
    double weeklyWorkHours = 0.0;

    double netWorth() const {
        return assets + savings - debt;
    }

    double cashFlow() const {
        return monthlyIncome.total() - monthlyExpenses.total() + householdTransfer;
    }

    bool isEmployed() const {
        return employmentStatus == EmploymentStatus::Employed
            || employmentStatus == EmploymentStatus::SelfEmployed;
    }
};
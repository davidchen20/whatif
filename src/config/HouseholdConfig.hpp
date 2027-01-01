#pragma once

#include "agents/Household.hpp"
#include "agents/Relationship.hpp"
#include <map>


// US baseline and provisional assumptions documented in docs/households.md.
struct HouseholdCompositionConfig {
    double partnerEducationMatch = .35;
    double familyEducationMatch = .20;
    double partnerWageCorrelation = .25;
    // Exact counts. Keys in the age and gap tables are inclusive lower bounds.
    std::map<int, double> householdSizeDistribution{
        {1, .29}, {2, .35}, {3, .15}, {4, .13}, {5, .05}, {6, .02}, {7, .01}
    };
    std::map<HouseholdType, double> householdTypeDistribution{
        {HouseholdType::Single, .29}, {HouseholdType::Couple, .28},
        {HouseholdType::Family, .30}, {HouseholdType::Roommates, .07},
        {HouseholdType::Multigenerational, .06}
    };
    // Initial married share, not a monthly transition probability.
    std::map<int, double> marriageRateByAge{
        {0, 0}, {18, .08}, {25, .40}, {35, .60}, {65, .55}
    };
    std::map<int, double> childrenDistribution{
        {0, .40}, {1, .25}, {2, .23}, {3, .09}, {4, .03}
    };
    std::map<int, double> parentAgeGapDistribution{
        {18, .15}, {25, .35}, {30, .30}, {35, .15}, {40, .05}
    };
    std::map<int, double> partnerAgeGapDistribution{
        {0, .50}, {3, .30}, {6, .15}, {10, .05}
    };
};

struct HouseholdFinanceConfig {
    double childCostFraction = .50; // Food, transportation and healthcare relative to a low-cost adult.
    double jointDepositFraction = 0; // Share of positive cash flow saved jointly.
    double jointBalanceFraction = .50;
    // Relative shares in member order, keyed by household size.
    std::map<int, std::vector<double>> customWeightsBySize;
    using Strategies = std::map<ContributionStrategy, double>;
    std::map<HouseholdType, Strategies> contributionStrategyDistribution{
        {HouseholdType::Single, {{ContributionStrategy::SingleProvider, 1.0}}},
        {HouseholdType::Couple, {{ContributionStrategy::Equal, .30},
            {ContributionStrategy::ProportionalToIncome, .70}}},
        {HouseholdType::Family, {{ContributionStrategy::SingleProvider, .30},
            {ContributionStrategy::ProportionalToIncome, .70}}},
        {HouseholdType::Roommates, {{ContributionStrategy::Equal, 1.0}}},
        {HouseholdType::Multigenerational, {{ContributionStrategy::Equal, .20},
            {ContributionStrategy::ProportionalToIncome, .80}}}
    };
    std::map<ExpenseCategory, double> sharedExpenseProbabilities{
        {ExpenseCategory::Housing, 1.0}, {ExpenseCategory::Utilities, 1.0},
        {ExpenseCategory::Groceries, .75}, {ExpenseCategory::Transportation, .20}
    };
    // Eligibility for joint accounts in multi-person households.
    double sharedSavingsProbability = .50;
    double sharedDebtProbability = .25;
};

struct FinancialSupportConfig {
    // Parent applies to a dependent child. Child describes the reverse direction.
    std::map<RelationshipType, SupportObligation> supportObligations{
        {RelationshipType::Parent, SupportObligation::Mandatory},
        {RelationshipType::Spouse, SupportObligation::Mandatory},
        {RelationshipType::Child, SupportObligation::Voluntary},
        {RelationshipType::Partner, SupportObligation::Voluntary},
        {RelationshipType::Sibling, SupportObligation::Voluntary},
        {RelationshipType::ExtendedFamily, SupportObligation::Voluntary},
        {RelationshipType::Roommate, SupportObligation::Voluntary},
        {RelationshipType::Other, SupportObligation::None}
    };
    double voluntarySupportProbability = .50;
    double maxSupportFraction = .25; // Voluntary share of available funds.
    int dependentAgeLimit = 18; // Exclusive.
};

struct IndependentLivingConfig {
    bool enabled = false;
    double moveOutProbability = .02;
    double studentMultiplier = .5;
    double returnProbability = .5;
    void validate() const;
};

struct PartnershipConfig {
    double matchingProbability = 0;
    double separationProbability = 0;
    double divorceProbability = 0;
    bool enabled() const { return matchingProbability || separationProbability || divorceProbability; }
    void validate() const;
};

struct HouseholdConfig {
    HouseholdCompositionConfig composition;
    HouseholdFinanceConfig finance;
    FinancialSupportConfig support;
    IndependentLivingConfig independentLiving;
    double monthlyMarriageProbability = 0;
    PartnershipConfig partnerships;
    void validate() const;
};

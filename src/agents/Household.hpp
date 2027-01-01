#pragma once

#include <optional>
#include <vector>

enum class HouseholdType { Single, Couple, Family, Roommates, Multigenerational };

enum class ContributionStrategy {
    Equal,
    ProportionalToIncome,
    SingleProvider,
    Custom
};

enum class ExpenseCategory {
    Housing,
    Utilities,
    Groceries,
    Transportation,
    Healthcare,
    Education,
    Discretionary,
    DebtPayments,
    Taxes,
    Unexpected
};

struct SharedExpense {
    ExpenseCategory category = ExpenseCategory::Housing;
    std::optional<double> fixedAmount; // Otherwise price from member costs each month.
    double amount = 0.0; // Monthly total across all participants.
    std::vector<int> participantIds;
    std::optional<ContributionStrategy> contributionStrategy; // Inherit household default when unset.
    std::vector<double> customWeights; // Same order as participantIds.
    std::optional<int> providerId; // Used for SingleProvider.
    bool includeReturningResidents = true; // Cleared when a named subset is observed.
};

struct Household {
    HouseholdType type = HouseholdType::Single;
    int id = -1;
    std::vector<int> memberIds;
    ContributionStrategy defaultContributionStrategy = ContributionStrategy::Equal;
    std::vector<SharedExpense> sharedExpenses;

    bool sharedSavingsEnabled = false;
    bool sharedDebtEnabled = false;
    double sharedSavings = 0.0;
    double sharedDebt = 0.0;
};

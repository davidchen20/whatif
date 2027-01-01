#pragma once
#include <algorithm>

// A spell uses cent-sized gaps so floating point residue after a transfer
// cannot create a new month of hardship. Opening balances are not income.
struct Hardship {
    int months = 0, shortMonths = 0, consecutive = 0, longest = 0, recoveries = 0;
    int depletionEvents = 0, borrowingMonths = 0;
    double totalGap = 0, totalBorrowed = 0;
    double previousSavings = 0, previousDebt = 0;

    Hardship(double savings, double debt) : previousSavings(savings), previousDebt(debt) {}

    void record(double gap, double savings, double debt) {
        ++months;
        if (gap >= .01) {
            ++shortMonths;
            totalGap += gap;
            longest = std::max(longest, ++consecutive);
        } else {
            if (consecutive) ++recoveries;
            consecutive = 0;
        }
        if (previousSavings >= .01 && savings < .01) ++depletionEvents;
        // Personal repayment and new borrowing are mutually exclusive.
        const double loan = std::max(0., debt - previousDebt);
        if (loan >= .01) ++borrowingMonths;
        totalBorrowed += loan;
        previousSavings = savings;
        previousDebt = debt;
    }
};

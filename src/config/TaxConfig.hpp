#pragma once

#include <array>

enum class IncomeTaxModel { Flat, Federal2026 };
enum class FilingStatus { Single, MarriedJoint };

struct TaxBracket {
    double lowerBound;
    double rate;
};

struct TaxSchedule {
    double standardDeduction;
    std::array<TaxBracket, 7> brackets;
    void validate() const;
};

// IRS Rev. Proc. 2025-32, 2026 ordinary income. All amounts are annual USD.
struct TaxConfig {
    IncomeTaxModel model = IncomeTaxModel::Flat;
    TaxSchedule single{16100, {{
        {0, .10}, {12400, .12}, {50400, .22}, {105700, .24},
        {201775, .32}, {256225, .35}, {640600, .37}
    }}};
    TaxSchedule joint{32200, {{
        {0, .10}, {24800, .12}, {100800, .22}, {211400, .24},
        {403550, .32}, {512450, .35}, {768700, .37}
    }}};
};

#include "StatisticsSystem.hpp"
#include <algorithm>
#include <numeric>

namespace {
double ratio(double numerator, double denominator) {
    return denominator == 0 ? 0 : numerator / denominator;
}

// Only scratch buffers are reordered. The population stays in simulation order.
double median(std::vector<double>& values) {
    if (values.empty()) return 0;
    auto mid = values.begin() + values.size() / 2;
    std::nth_element(values.begin(), mid, values.end());
    if (values.size() % 2) return *mid;
    return std::midpoint(*std::max_element(values.begin(), mid), *mid);
}

// For ascending incomes, accumulate each income's distance from all lower incomes.
double incomeGini(std::vector<double>& incomes) {
    std::sort(incomes.begin(), incomes.end());
    long double sum = 0, differences = 0;
    for (std::size_t i = 0; i < incomes.size(); ++i) {
        const long double income = incomes[i];
        differences += income * i - sum;
        sum += income;
    }
    return sum == 0 ? 0 : static_cast<double>(differences / (incomes.size() * sum));
}
}

MonthlyStatistics StatisticsSystem::collect(const std::vector<Person>& population,
                                            const Government& government,
                                            const MonthlyFlows& flows, int month,
                                            const std::vector<Household>& homes) {
    MonthlyStatistics s;
    s.month = month;
    s.population = std::count_if(population.begin(), population.end(), [](const auto& p) { return p.resident(); });
    s.mortalityEnabled = flows.mortalityEnabled;
    s.childcareEnabled = flows.childcareEnabled;
    s.childcare = flows.childcare;
    s.schoolExpenses = flows.schoolExpenses;
    s.otherCare = flows.otherCare;
    s.childcareSubsidy = flows.childcareSubsidy;
    s.independentLivingEnabled = flows.independentLivingEnabled;
    s.partnershipsEnabled = flows.partnershipsEnabled;
    s.cohabitations = flows.cohabitations;
    s.separations = flows.separations;
    s.divorces = flows.divorces;
    s.marriagesEnabled = flows.marriagesEnabled;
    s.marriages = flows.marriages;
    s.departures = flows.departures;
    s.returnsHome = flows.returnsHome;
    s.migrationEnabled = flows.migrationEnabled;
    s.openingPopulation = flows.openingPopulation;
    s.immigrants = flows.immigrants;
    s.emigrants = flows.emigrants;
    s.incomingAssets = flows.incomingAssets;
    s.outgoingAssets = flows.outgoingAssets;
    s.incomingDebt = flows.incomingDebt;
    s.outgoingDebt = flows.outgoingDebt;
    s.birthsEnabled = flows.birthsEnabled;
    s.births = flows.births;
    s.newBorrowing = flows.loansIssued;
    s.deaths = flows.deaths;
    s.estateRepayments = flows.estateRepayments;
    s.debtWrittenOff = flows.debtWrittenOff;
    s.inherited = flows.inherited;
    s.estateAssetSales = flows.estateAssetSales;
    s.unclaimedEstates = flows.unclaimedEstates;
    s.publicCare = flows.publicCare;
    std::vector<double> incomes, savings, debts, wealth, adultWealth;
    for (auto* values : {&incomes, &savings, &debts, &wealth, &adultWealth}) values->reserve(population.size());
    // Attribute joint balances to adults for comparable person-level distributions.
    std::vector<double> jointSavings, jointDebt;
    if (!homes.empty()) {
        s.households = static_cast<int>(homes.size());
        s.meanHouseholdSize = ratio(s.population, s.households);
        s.housingCostsAvoided = flows.housingCostsAvoided;
        s.supportPaid = flows.supportPaid;
        std::vector<double> homeWealth;
        homeWealth.reserve(homes.size());
        int belowEssentials = 0;
        jointSavings.resize(population.size());
        jointDebt.resize(population.size());
        for (const auto& home : homes) {
            s.jointSavings += home.sharedSavings;
            s.jointDebt += home.sharedDebt;
            double value = home.sharedSavings - home.sharedDebt;
            double takeHome = 0, required = 0;
            for (int id : home.memberIds) {
                const auto& p = population.at(id);
                value += p.netWorth();
                takeHome += p.monthlyIncome.total() - p.monthlyExpenses.taxes;
                required += p.monthlyExpenses.essentials();
            }
            homeWealth.push_back(value);
            if (takeHome < required) ++belowEssentials;
            auto adult = [&](int id) { return population.at(id).age >= 18; };
            int count = std::count_if(home.memberIds.begin(), home.memberIds.end(), adult);
            for (int id : home.memberIds) {
                if (!adult(id)) continue;
                jointSavings[id] = home.sharedSavings / count;
                jointDebt[id] = home.sharedDebt / count;
            }
        }
        s.medianHouseholdNetWorth = median(homeWealth);
        s.householdEssentialsShortfallRate = ratio(belowEssentials, s.households);
    }
    int afterSupport = 0;
    int borrowers = 0, negativeNetWorth = 0, shortfalls = 0;
    for (const Person& p : population) {
        if (!p.resident()) continue;
        if (!p.birthMonth && !p.arrivalMonth) {
            ++s.startingResidents;
            s.startingResidentIncome += p.monthlyIncome.total();
        }
        s.children += p.age < 18;
        s.livingNewbornCohort += p.birthMonth > 0;
        if (p.isEmployed()) ++s.employed;
        if (p.employmentStatus == EmploymentStatus::Unemployed) ++s.unemployed;
        if (p.employmentStatus == EmploymentStatus::Retired) ++s.retired;
        if (p.age >= 16 && (p.employmentStatus == EmploymentStatus::OutsideLaborForce ||
                            p.employmentStatus == EmploymentStatus::Retired))
            ++s.outsideLaborForce;
        if (p.isStudent) ++s.students;
        const double saved = p.savings + (homes.empty() ? 0 : jointSavings.at(p.id));
        const double owed = p.debt + (homes.empty() ? 0 : jointDebt.at(p.id));
        if (owed > 0) ++borrowers;

        const double income = p.monthlyIncome.total();
        incomes.push_back(income);
        savings.push_back(saved);
        debts.push_back(owed);
        const double netWorth = p.assets + saved - owed;
        wealth.push_back(netWorth);
        if (netWorth < 0) ++negativeNetWorth;

        const auto& expenses = p.monthlyExpenses;
        const double disposable = income - expenses.taxes;
        if (p.age >= 18) {
            adultWealth.push_back(netWorth);
            if (disposable < p.monthlyExpenses.essentials()) ++shortfalls;
            if (disposable + p.netSupport < p.monthlyExpenses.essentials()) ++afterSupport;
        }
        s.totalIncome += income;
        s.disposableIncome += disposable;
        s.unexpectedExpenses += p.monthlyExpenses.unexpected;
        s.totalSavings += saved;
        s.totalDebt += owed;
    }

    const int laborForce = s.employed + s.unemployed;
    s.unemploymentRate = ratio(s.unemployed, laborForce);
    s.laborForceParticipationRate = ratio(laborForce, laborForce + s.outsideLaborForce);
    s.shareInDebt = ratio(borrowers, s.population);
    s.meanIncome = ratio(s.totalIncome, s.population);
    s.meanSavings = ratio(s.totalSavings, s.population);
    s.meanDebt = ratio(s.totalDebt, s.population);
    s.giniCoefficient = incomeGini(incomes);
    if (!incomes.empty())
        s.medianIncome = std::midpoint(incomes[(incomes.size() - 1) / 2], incomes[incomes.size() / 2]);
    s.medianSavings = median(savings);
    s.medianDebt = median(debts);
    s.medianNetWorth = median(wealth);
    s.adultMedianNetWorth = median(adultWealth);
    s.shareNegativeNetWorth = ratio(negativeNetWorth, s.population);
    s.adultEssentialsShortfallRate = ratio(shortfalls, adultWealth.size());
    s.adultShortfallAfterSupportRate = ratio(afterSupport, adultWealth.size());
    s.totalConsumption = flows.purchasesReceived;
    s.savingsRate = ratio(s.disposableIncome - s.totalConsumption, s.disposableIncome);

    s.governmentExpenditure = government.totalExpenditure();
    s.governmentDebt = government.debt;
    s.healthcareExpenditure = government.healthcareExpenditure;
    s.outOfPocketHealthcare = flows.outOfPocketHealthcare;
    s.healthcareWageTax = government.healthcareWageTax;
    s.coveredPeople = flows.coveredPeople;
    s.incomeTaxRevenue = government.incomeTaxRevenue;
    s.socialSecurityRevenue = government.socialSecurityRevenue;
    s.medicareRevenue = government.medicareRevenue;
    s.employerPayroll = government.employerPayroll;
    s.socialSecurityExpenditure = government.socialSecurityExpenditure;
    s.beneficiaries = government.beneficiaries;
    s.taxRevenue = government.totalRevenue();
    s.budgetBalance = government.budgetBalance();
    s.unemploymentExpenditure = government.unemploymentExpenditure;
    s.ubiExpenditure = government.ubiExpenditure;
    return s;
}

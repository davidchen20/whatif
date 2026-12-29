#include "SocialSecuritySystem.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>

namespace {
int credits(double wages, const PayrollConfig& config) {
    return static_cast<int>(std::min(4., wages / config.earningsPerCredit));
}

void saveYear(EarningsRecord& record, double wages, const PayrollConfig& config) {
    if (wages <= 0) return;
    const double covered = std::min(wages, config.wageBase);
    auto& years = record.highestYears;
    if (years.size() < 35) years.push_back(covered);
    else {
        auto lowest = std::min_element(years.begin(), years.end());
        *lowest = std::max(*lowest, covered);
    }
}
}

void SocialSecuritySystem::initialize(std::span<Person> people, const PayrollConfig& config,
                                      const EmploymentConfig& jobs, unsigned seed) {
    for (double rate : {config.socialSecurityRate, config.medicareRate,
                        config.additionalMedicareRate, config.priorWorkProbability})
        if (!(rate >= 0 && rate <= 1)) throw std::invalid_argument("Invalid payroll rate");
    for (double limit : {config.wageBase, config.earningsPerCredit, config.withholdingThreshold})
        if (!std::isfinite(limit) || limit <= 0) throw std::invalid_argument("Invalid payroll threshold");
    if (config.claimAge < 1) throw std::invalid_argument("Invalid claim age");
    if (!config.estimatePriorEarnings) return;
    std::seed_seq historySeed{seed, 10u};
    std::mt19937 rng(historySeed);
    std::normal_distribution<double> shock;
    std::bernoulli_distribution worked(config.priorWorkProbability);
    std::bernoulli_distribution partTime(jobs.partTimeProbability);
    for (auto& p : people) {
        // Synthetic careers ending before the first simulated year, in 2026 dollars.
        const double hourly = jobs.medianHourlyWage * jobs.effectsFor(p.education).startingWage
                            * std::exp(jobs.wageLogStdDev * shock(rng));
        for (int age = 22; age < std::min(p.age, config.claimAge); ++age) {
            if (!worked(rng)) continue;
            const double wages = hourly * 52 * (partTime(rng) ? jobs.partTimeHours : jobs.fullTimeHours);
            p.earnings.credits += credits(wages, config);
            saveYear(p.earnings, wages, config);
        }
    }
}

double SocialSecuritySystem::retirementBenefit(const EarningsRecord& record) {
    if (record.credits < 40) return 0;
    const double total = std::accumulate(record.highestYears.begin(), record.highestYears.end(), 0.);
    const auto monthly = static_cast<long long>(total / 420);
    // 2026 PIA formula in cents, rounded down to whole dollars for payment.
    const auto cents = 90 * std::min(monthly, 1286LL)
                     + 32 * std::clamp(monthly - 1286, 0LL, 6463LL)
                     + 15 * std::max(0LL, monthly - 7749);
    return cents / 100;
}

void SocialSecuritySystem::recordMonth(Person& person, const PayrollConfig& config, int month) {
    auto& r = person.earnings;
    if (month == 1) r.yearWages = 0;
    const double previous = r.yearWages;
    r.yearWages += person.monthlyIncome.wages;
    const int earned = credits(r.yearWages, config) - credits(previous, config);
    r.credits += earned;
    // Completed years enter the benefit calculation the following January.
    if (person.age >= config.claimAge && (month == 1 || earned > 0))
        r.monthlyBenefit = retirementBenefit(r);
    if (month == 12) saveYear(r, r.yearWages, config);
}

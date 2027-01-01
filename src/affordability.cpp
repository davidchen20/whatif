// Fixed, paired household affordability study. No model defaults are changed.
#include "simulation/Experiment.hpp"
#include "simulation/Simulation.hpp"
#include "statistics/Hardship.hpp"
#include <charconv>
#include <fstream>
#include <iomanip>
#include <iostream>

namespace fs = std::filesystem;

namespace {
constexpr int months = 120;

struct Diagnostics {
    bool checkBaseline = false;
    std::vector<Hardship> histories;
    std::vector<double> jointDebt;
    std::ofstream adults, homes;

    void open(const fs::path& directory) {
        for (auto* stream : {&adults, &homes}) {
            stream->exceptions(std::ios::failbit | std::ios::badbit);
            *stream << std::setprecision(17);
        }
        adults.open(directory / "adults.csv");
        homes.open(directory / "homes.csv");
        adults << "scenario,month,id,home,age,status,student,standard,net,housing,utilities,food,transport,"
                  "healthcare,tuition,unexpected,essentials,support,before,after,gap,savings,debt,loan,"
                  "adult_months,short_months,current_spell,longest_spell,recoveries,total_gap,"
                  "depletions,borrowing_months,total_borrowed,social_security\n";
        homes << "scenario,month,home,type,adults,children,earners,net,essentials,shortfall,"
                 "savings,debt,loan,joint_loan,unfunded_10000\n";
    }

    void observe(const std::string& scenario, const Simulation& sim) {
        const int month = static_cast<int>(sim.monthlyHistory().size());
        if (!month) {
            histories.clear();
            jointDebt.clear();
            for (const auto& p : sim.people()) histories.emplace_back(p.savings, p.debt);
            for (const auto& h : sim.households()) jointDebt.push_back(h.sharedDebt);
            return;
        }
        const bool snapshot = month == months || (checkBaseline && month == 1) || (scenario == "baseline" &&
            (month == 1 || month == 2 || month == 3 || month == 12 || month == 60));
        double loans = 0;
        for (const auto& home : sim.households()) {
            const double jointLoan = std::max(0., home.sharedDebt - jointDebt.at(home.id));
            jointDebt[home.id] = home.sharedDebt;
            // One-month stress test. Existing balances stay outstanding.
            double unfunded = std::min(jointLoan, std::max(0., home.sharedDebt - 10000.));
            double borrowed = jointLoan, savings = home.sharedSavings, debt = home.sharedDebt;
            double disposable = 0, required = 0;
            int count = 0, earners = 0;
            for (int id : home.memberIds) {
                const auto& p = sim.people().at(id);
                const auto& e = p.monthlyExpenses;
                const double net = p.monthlyIncome.total() - e.taxes;
                disposable += net;
                required += e.essentials();
                savings += p.savings;
                debt += p.debt;
                earners += p.monthlyIncome.wages > 0;
                auto& history = histories.at(id);
                const double loan = std::max(0., p.debt - history.previousDebt);
                borrowed += loan;
                unfunded += std::min(loan, std::max(0., p.debt - 10000.));
                if (p.age < 18) {
                    history = Hardship(p.savings, p.debt);
                    continue;
                }
                ++count;
                const double gap = e.essentials() - (net + p.netSupport);
                history.record(gap, p.savings, p.debt);
                if (!snapshot) continue;
                adults << scenario << ',' << month << ',' << id << ',' << home.id << ',' << p.age
                       << ',' << static_cast<int>(p.employmentStatus) << ',' << p.isStudent
                       << ',' << static_cast<int>(p.livingStandard) << ',' << net << ',' << e.housing
                       << ',' << e.utilities << ',' << e.food << ',' << e.transportation << ',' << e.healthcare
                       << ',' << e.education << ',' << e.unexpected << ',' << e.essentials() << ',' << p.netSupport
                       << ',' << (net < e.essentials()) << ',' << (gap > 0) << ',' << std::max(0., gap)
                       << ',' << p.savings << ',' << p.debt << ',' << loan << ',' << history.months
                       << ',' << history.shortMonths << ',' << history.consecutive << ',' << history.longest
                       << ',' << history.recoveries << ',' << history.totalGap << ',' << history.depletionEvents
                       << ',' << history.borrowingMonths << ',' << history.totalBorrowed << ',' << p.earnings.monthlyBenefit << '\n';
            }
            loans += borrowed;
            if (snapshot)
                homes << scenario << ',' << month << ',' << home.id << ',' << static_cast<int>(home.type)
                      << ',' << count << ',' << home.memberIds.size() - count << ',' << earners
                      << ',' << disposable << ',' << required << ',' << (disposable < required)
                      << ',' << savings << ',' << debt << ',' << borrowed << ',' << jointLoan << ',' << unfunded << '\n';
        }
        if (std::abs(loans - sim.monthlyFlows().loansIssued) > 1e-6 + loans * 1e-12)
            throw std::runtime_error("Loan reconstruction failed in " + scenario + " month " + std::to_string(month));
    }
};

template<class T>
T number(std::string_view text) {
    T value;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) throw std::invalid_argument("Invalid number");
    return value;
}
}

int main(int argc, char** argv) try {
    const bool checkBaseline = argc == 5 && std::string_view(argv[4]) == "--baseline";
    const bool lifecycle = argc == 5 && std::string_view(argv[4]) == "--lifecycle";
    if (argc != 4 && !checkBaseline && !lifecycle)
        throw std::invalid_argument("Usage: whatif_affordability OUTPUT SEED POPULATION [--baseline|--lifecycle]");
    const fs::path output = argv[1];
    Experiment study(number<int>(argv[3]), number<unsigned>(argv[2]), months);
    ScenarioConfig baseline;
    baseline.useHouseholds = true;
    study.addScenario("baseline", baseline);
    if (checkBaseline || lifecycle) {
        // BLS Table 3.3, 2025 participation. See docs/baseline.md.
        auto ages = baseline;
        ages.population.participationByAge = {{16, .362}, {20, .714}, {25, .836}, {35, .844},
                                             {45, .825}, {55, .666}, {65, .267}, {75, .085}};
        study.addScenario("ages", ages);
        if (lifecycle) {
            auto dynamic = ages;
            // Illustrative turnover and retirement hazards, see docs/lifecycle.md.
            constexpr double hireShare = 4262. / (4262 + 1715);
            for (auto [age, target] : ages.population.participationByAge) {
                const double turnover = age < 25 ? .12 : .06;
                const double entry = target * turnover;
                const double retirement = age >= 75 ? .025 : age >= 65 ? .01 : age >= 55 ? .002 : 0;
                dynamic.employment.transitionsByAge[age] = {
                    entry * hireShare, entry * (1 - hireShare), (1 - target) * turnover, retirement};
            }
            study.addScenario("lifecycle", dynamic);
            ages.policy.payroll.enabled = dynamic.policy.payroll.enabled = true;
            study.addScenario("ages_payroll", ages);
            study.addScenario("lifecycle_payroll", dynamic);
        } else {
            auto search = baseline;
            // Dec 2024 CPS matched flows from outside to unemployed / all outside.
            search.employment.monthlyStartSearchingProbability = 1715. / (1715 + 4262 + 95028);
            study.addScenario("search", search);
            auto payroll = baseline;
            payroll.policy.payroll.enabled = true;
            study.addScenario("payroll", payroll);
            ages.policy = payroll.policy;
            ages.employment = search.employment;
            study.addScenario("combined", ages);
        }
    } else for (auto [suffix, factor] : {std::pair{"low", .8}, std::pair{"high", 1.2}}) {
        auto wages = baseline, housing = baseline;
        wages.employment.medianHourlyWage *= factor;
        for (auto& cost : housing.costs.housing) cost *= factor;
        study.addScenario(std::string("wages_") + suffix, wages);
        study.addScenario(std::string("housing_") + suffix, housing);
    }
    if (!fs::create_directories(output)) throw std::invalid_argument("Output already exists");
    Diagnostics data;
    data.checkBaseline = checkBaseline || lifecycle;
    data.open(output);
    study.run([&](const auto& name, const auto& sim) { data.observe(name, sim); });
    data.adults.close();
    data.homes.close();
    study.exportBundle(output / "experiment");
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

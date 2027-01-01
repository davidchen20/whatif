// Run one scenario in a private working directory supplied by the dashboard.
#include "simulation/Simulation.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>

int main() try {
    int population, months, track;
    long long seed;
    PolicyConfig policy;
    EmploymentConfig jobs;
    if (!(std::cin >> population >> months >> seed >> track >> policy.incomeTaxRate
          >> policy.monthlyUBI >> policy.monthlyUnemploymentBenefit
          >> jobs.monthlyJobLossProbability >> jobs.retirementSavingsYears)
        || population < 1 || months < 1 || track < 0 || track >= population
        || seed < 0 || seed > std::numeric_limits<unsigned>::max())
        throw std::invalid_argument("Invalid dashboard run settings");

    policy.ubiEnabled = policy.monthlyUBI > 0;
    // Older dashboard requests can omit trailing options.
    auto hasOption = [] { return !std::cin.eof() && (std::cin >> std::ws).peek() != EOF; };
    bool households = false, progressive = false;
    if (hasOption() && !(std::cin >> households))
        throw std::invalid_argument("Invalid household mode");
    if (hasOption() && !(std::cin >> progressive))
        throw std::invalid_argument("Invalid tax model");
    if (progressive) policy.tax.model = IncomeTaxModel::Federal2026;
    if (hasOption() && !(std::cin >> policy.payroll.enabled))
        throw std::invalid_argument("Invalid payroll mode");
    if (hasOption()) {
        int coverage;
        auto& care = policy.healthcare;
        if (!(std::cin >> coverage >> care.eligibilityAge >> care.publicShare >> care.wageTaxRate)
            || coverage < 0 || coverage > 2)
            throw std::invalid_argument("Invalid healthcare settings");
        care.model = static_cast<HealthcareModel>(coverage);
    }
    if (hasOption()) throw std::invalid_argument("Unexpected dashboard settings");
    Simulation sim;
    sim.updatePolicy(policy);
    sim.initializePopulation(population, seed, {}, jobs, {}, {},
                             households ? std::optional{HouseholdConfig{}} : std::nullopt);
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open("person.csv");
    out << std::setprecision(15)
        << "month,age,employment,student,income,taxes,transfers,spending,unexpected_expenses,"
           "debt_payments,savings,debt,net_worth,employee_payroll_tax,social_security_benefit,"
           "public_healthcare,out_of_pocket_healthcare,healthcare_wage_tax";
    if (households) out << ",net_support,housing_contribution,net_joint_transfer";
    out << '\n';
    constexpr const char* statuses[] = {"Employed", "Unemployed", "Self-employed", "Retired", "Outside labor force"};
    for (int i = 0; i < months; ++i) {
        sim.step();
        const auto& p = sim.people().at(track);
        const auto& e = p.monthlyExpenses;
        out << i + 1 << ',' << p.age << ',' << statuses[static_cast<int>(p.employmentStatus)]
            << ',' << p.isStudent << ',' << p.monthlyIncome.total() << ',' << e.taxes
            << ',' << p.monthlyIncome.governmentTransfers << ',' << e.total() - e.taxes - e.debtPayments
            << ',' << e.unexpected << ',' << e.debtPayments << ',' << p.savings << ',' << p.debt
            << ',' << p.netWorth() << ',' << p.earnings.employeeTax << ',' << p.earnings.monthlyBenefit
            << ',' << p.publicHealthcare << ',' << p.outOfPocketHealthcare << ',' << p.healthcareWageTax;
        if (households)
            out << ',' << p.netSupport << ',' << e.housing << ',' << p.householdTransfer - p.netSupport;
        out << '\n';
    }
    out.close();
    sim.exportCsv();
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

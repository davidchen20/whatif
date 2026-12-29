// Run one scenario in a private working directory supplied by the dashboard.
#include "simulation/Simulation.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>

int main() try {
    int population, months, track;
    unsigned seed;
    PolicyConfig policy;
    EmploymentConfig jobs;
    if (!(std::cin >> population >> months >> seed >> track >> policy.incomeTaxRate
          >> policy.monthlyUBI >> policy.monthlyUnemploymentBenefit
          >> jobs.monthlyJobLossProbability >> jobs.retirementSavingsYears)
        || population < 1 || months < 1 || track < 0 || track >= population
        || policy.incomeTaxRate < 0 || policy.incomeTaxRate > 1
        || policy.monthlyUBI < 0 || policy.monthlyUnemploymentBenefit < 0)
        throw std::invalid_argument("Invalid dashboard run settings");

    policy.ubiEnabled = policy.monthlyUBI > 0;
    bool households = false;
    if (!(std::cin >> households) && !std::cin.eof())
        throw std::invalid_argument("Invalid household mode");
    bool progressive = false;
    if (std::cin >> progressive) {
        if (progressive) policy.tax.model = IncomeTaxModel::Federal2026;
    } else if (!std::cin.eof()) throw std::invalid_argument("Invalid tax model");
    if (!(std::cin >> policy.payroll.enabled) && !std::cin.eof())
        throw std::invalid_argument("Invalid payroll mode");
    int coverage;
    auto& care = policy.healthcare;
    if (std::cin >> coverage) {
        if (coverage < 0 || coverage > 2 ||
            !(std::cin >> care.eligibilityAge >> care.publicShare >> care.wageTaxRate))
            throw std::invalid_argument("Invalid healthcare settings");
        care.model = static_cast<HealthcareModel>(coverage);
        care.validate();
    }
    Simulation sim;
    sim.initializePopulation(population, seed, {}, jobs, {}, {},
                             households ? std::optional{HouseholdConfig{}} : std::nullopt);
    sim.updatePolicy(policy);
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

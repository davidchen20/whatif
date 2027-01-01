#include "simulation/Simulation.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
struct Audit {
    const char* scenario;
    unsigned seed;
    int month = 0;

    void check(const char* item, double actual, double expected, int id = -1) const {
        if (std::isfinite(actual) && std::isfinite(expected) &&
            std::abs(actual - expected) <= 1e-6 + 1e-12 * std::abs(expected)) return;
        std::cerr << std::setprecision(17) << scenario << " seed=" << seed << " month=" << month
                  << " " << item << " id=" << id << " expected=" << expected
                  << " actual=" << actual << " difference=" << actual - expected << '\n';
        throw std::runtime_error("Accounting mismatch");
    }

    void stock(const char* item, double amount, int id = -1) const {
        check(item, amount, std::max(0., amount), id);
    }
};

struct Balance { double savings, debt; };

void run(Audit audit, int count, PolicyConfig policy, std::optional<HouseholdConfig> homes,
         LivingCosts costs = {}, FinancialShockConfig shocks = {},
         PopulationConfig population = {}, EmploymentConfig jobs = {}) {
    Simulation sim(costs);
    sim.initializePopulation(count, audit.seed, population, jobs, {}, shocks, homes);
    sim.updatePolicy(policy);
    std::vector<Balance> personal, joint;
    for (const auto& p : sim.people()) personal.push_back({p.savings, p.debt});
    for (const auto& h : sim.households()) joint.push_back({h.sharedSavings, h.sharedDebt});
    std::vector<double> jointPayments(count);
    for (audit.month = 1; audit.month <= 25; ++audit.month) {
        const auto before = sim.getGovernment();
        sim.step();
        double ubi = 0;
        if (policy.ubiEnabled)
            for (const auto& p : sim.people())
                if (p.age >= 18) ubi += policy.monthlyUBI;
        const auto& g = sim.getGovernment();
        const auto& f = sim.monthlyFlows();
        const auto& stats = sim.monthlyHistory().back();
        audit.check("population", sim.people().size(), count);
        audit.check("households", sim.households().size(), joint.size());
        double savings = 0, debt = 0, cashChange = 0, borrowed = 0, paid = 0;
        double earnings = 0, purchases = 0, taxes = 0, payroll = 0, levy = 0;
        double unemployment = 0, received = 0, sent = 0;
        double benefits = 0, pensions = 0, care = 0, patient = 0;
        for (int i = 0; i < count; ++i) {
            const auto& p = sim.people()[i];
            const auto& e = p.monthlyExpenses;
            const auto& income = p.monthlyIncome;
            const auto old = personal[i];
            audit.check("person", p.id, i, i);
            audit.stock("savings", p.savings, i);
            audit.stock("debt", p.debt, i);
            const double spending = e.housing + e.utilities + e.food + e.transportation +
                e.healthcare + e.education + e.discretionary + e.unexpected;
            const double external = income.wages + income.investmentIncome + income.other;
            const double available = old.savings + external + income.governmentTransfers +
                p.householdTransfer - spending - e.taxes - e.debtPayments;
            const double loan = std::max(0., -available);
            audit.check("closing savings", p.savings, std::max(0., available), i);
            // Debt payments include the member's share of joint repayment.
            const double repayment = old.debt + loan - p.debt;
            jointPayments[i] = e.debtPayments - repayment;
            audit.stock("personal repayment", repayment, i);
            audit.stock("joint repayment", jointPayments[i], i);
            if (!homes) {
                audit.check("individual joint payment", jointPayments[i], 0, i);
                audit.check("individual transfer", p.householdTransfer, 0, i);
            }
            cashChange += p.savings - old.savings;
            personal[i] = {p.savings, p.debt};
            savings += p.savings;
            debt += p.debt;
            borrowed += loan;
            paid += e.debtPayments;
            purchases += spending;
            earnings += external;
            taxes += e.taxes;
            payroll += p.earnings.employeeTax;
            levy += p.healthcareWageTax;
            if (policy.unemploymentBenefitsEnabled && p.employmentStatus == EmploymentStatus::Unemployed)
                unemployment += policy.monthlyUnemploymentBenefit;
            received += std::max(0., p.netSupport);
            sent += std::max(0., -p.netSupport);
            benefits += income.governmentTransfers;
            pensions += p.earnings.monthlyBenefit;
            care += p.publicHealthcare;
            patient += p.outOfPocketHealthcare;
        }
        double jointSavings = 0, jointDebt = 0;
        for (size_t i = 0; i < joint.size(); ++i) {
            const auto& h = sim.households()[i];
            const auto old = joint[i];
            audit.stock("joint savings", h.sharedSavings, i);
            audit.stock("joint debt", h.sharedDebt, i);
            double support = 0, transfers = 0, repayment = 0;
            for (int id : h.memberIds) {
                const auto& p = sim.people().at(id);
                support += p.netSupport;
                transfers += p.householdTransfer;
                repayment += jointPayments[id];
            }
            const double loan = std::max(0., h.sharedDebt - old.debt);
            audit.check("net support", support, 0, i);
            audit.check("joint cash", h.sharedSavings, old.savings + loan - transfers, i);
            audit.check("joint liabilities", h.sharedDebt, old.debt + loan - repayment, i);
            borrowed += loan;
            cashChange += h.sharedSavings - old.savings;
            jointSavings += h.sharedSavings;
            jointDebt += h.sharedDebt;
            joint[i] = {h.sharedSavings, h.sharedDebt};
        }
        audit.check("joint savings reported", stats.jointSavings, jointSavings);
        audit.check("joint debt reported", stats.jointDebt, jointDebt);
        audit.check("savings reported", stats.totalSavings, savings + jointSavings);
        audit.check("debt reported", stats.totalDebt, debt + jointDebt);
        audit.check("external income", f.incomePaid, earnings);
        audit.check("private purchases", f.purchasesReceived, purchases);
        audit.check("private borrowing", f.loansIssued, borrowed);
        audit.check("repayments", f.loanRepayments, paid);
        audit.check("patient liability", f.outOfPocketHealthcare, patient);
        audit.check("public healthcare", f.publicHealthcare, care);
        audit.check("health spending", g.healthcareExpenditure, care);
        audit.check("health levy", g.healthcareWageTax, levy);
        audit.check("employer contribution", f.employerPayroll, g.employerPayroll);
        audit.check("payroll taxes", g.socialSecurityRevenue + g.medicareRevenue,
                    payroll + f.employerPayroll);
        audit.check("income tax", g.incomeTaxRevenue, taxes - payroll - levy);
        audit.check("support received", received, sent);
        // A member can both send and receive, so gross volume bounds net receipts.
        audit.stock("gross support less net receipts", f.supportPaid - received);
        audit.check("reported support", stats.supportPaid, f.supportPaid);
        audit.check("UBI", g.ubiExpenditure, ubi);
        audit.check("unemployment benefits", g.unemploymentExpenditure, unemployment);
        audit.check("pensions", g.socialSecurityExpenditure, pensions);
        audit.check("cash benefits", g.unemploymentExpenditure + g.ubiExpenditure + pensions, benefits);
        audit.check("reported revenue", stats.taxRevenue, taxes + f.employerPayroll);
        audit.check("reported expenditure", stats.governmentExpenditure, benefits + care);
        const double balance = taxes + f.employerPayroll - benefits - care;
        audit.check("budget", g.budgetBalance(), balance);
        audit.check("public borrowing", f.governmentLoansIssued, std::max(0., -before.treasury - balance));
        audit.check("public debt", g.debt, before.debt + f.governmentLoansIssued);
        audit.check("treasury", g.treasury, std::max(0., before.treasury + balance));
        audit.check("economy cash change", cashChange + (g.treasury - before.treasury),
                    -f.externalCashChange());
    }
}
}

int main() {
    HouseholdConfig joint;
    joint.finance.sharedSavingsProbability = joint.finance.sharedDebtProbability = 1;
    joint.finance.jointDepositFraction = .25;
    PolicyConfig combined;
    combined.tax.model = IncomeTaxModel::Federal2026;
    combined.payroll.enabled = combined.ubiEnabled = true;
    combined.monthlyUBI = 1000;
    combined.healthcare = {HealthcareModel::Universal, 0, 1, .03};
    PolicyConfig deficit;
    deficit.incomeTaxRate = 0;
    deficit.ubiEnabled = true;
    deficit.monthlyUBI = 10000;
    PolicyConfig stress;
    stress.incomeTaxRate = 1;
    stress.unemploymentBenefitsEnabled = false;
    LivingCosts high;
    high.housing.fill(20000);
    FinancialShockConfig shocks;
    shocks.monthlyMedicalProbability = 1;
    PopulationConfig jobless;
    jobless.financialAccountOwnershipRate = 0;
    jobless.initialUnemploymentRate = 1;
    EmploymentConfig frozen;
    frozen.monthlyJobFindingProbability = frozen.monthlyJobLossProbability = 0;
    frozen.monthlyStartSearchingProbability = 0;
    PopulationConfig employed;
    employed.initialUnemploymentRate = 0;
    LivingCosts free;
    free.housing = free.food = free.transportation = free.healthcare = {};
    FinancialShockConfig quiet;
    quiet.monthlyMedicalProbability = quiet.monthlyRepairProbability = quiet.monthlyOtherProbability = 0;
    for (unsigned seed : {42u, 137u, 2026u}) {
        run({"individual", seed}, 200, {}, std::nullopt);
        run({"individual combined", seed}, 200, combined, std::nullopt);
        run({"household", seed}, 200, {}, HouseholdConfig{});
        run({"joint combined", seed}, 200, combined, joint);
        run({"no tax high UBI", seed}, 200, deficit, joint);
        run({"full tax high costs", seed}, 200, stress, joint, high, shocks);
        run({"no initial savings or jobs", seed}, 200, {}, joint, {}, {}, jobless, frozen);
        run({"zero basic costs", seed}, 200, {}, std::nullopt, free, quiet, employed, frozen);
        run({"single person", seed}, 1, {}, std::nullopt);
    }
}

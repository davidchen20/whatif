#include "HouseholdSystem.hpp"
#include "IndependentLiving.hpp"
#include "HealthcareSystem.hpp"
#include "systems/EducationSystem.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <stdexcept>

namespace {
using E = IndividualExpenses;
using Category = ExpenseCategory;
using Strategy = ContributionStrategy;

double E::*field(Category category) {
    switch (category) {
        case Category::Housing: return &E::housing;
        case Category::Utilities: return &E::utilities;
        case Category::Groceries: return &E::food;
        case Category::Transportation: return &E::transportation;
        case Category::Healthcare: return &E::healthcare;
        case Category::Education: return &E::education;
        case Category::Unexpected: return &E::unexpected;
        default: throw std::invalid_argument("Taxes, discretionary spending and debt payments settle separately");
    }
}

struct CareCosts {
    double childcare, school, other;
};

// Synthetic monthly dollars per minor. See docs/childcare.md.
CareCosts careCosts(int age) {
    if (age < 3) return {1000, 0, 100};
    if (age < 5) return {750, 0, 75};
    if (age < 13) return {300, 80, 50};
    return {0, 120, 40};
}

void chargeCare(Person& child, double adultIncome, MonthlyFlows& flows) {
    const auto costs = careCosts(child.age);
    const double subsidy = !child.publicCare && adultIncome <= 4000 ? costs.childcare * 0.5 : 0;
    child.monthlyExpenses.dependentCare = costs.childcare + costs.school + costs.other - subsidy;
    flows.childcare += costs.childcare;
    flows.schoolExpenses += costs.school;
    flows.otherCare += costs.other;
    flows.childcareSubsidy += subsidy;
}

double available(const Person& p) {
    return p.savings + p.cashFlow();
}

template<class People, class Shares>
void split(SharedExpense& bill, const Household& home, People& people,
           Shares& shared, std::set<std::pair<int, Category>>& assigned) {
    auto member = field(bill.category);
    auto strategy = bill.contributionStrategy.value_or(home.defaultContributionStrategy);
    if (strategy == Strategy::Custom && bill.customWeights.size() != bill.participantIds.size())
        throw std::invalid_argument("Custom split requires one weight per participant");

    double price = 0;
    std::vector<double> weights;
    int adults = 0;
    for (int id : bill.participantIds) {
        if (std::find(home.memberIds.begin(), home.memberIds.end(), id) == home.memberIds.end() ||
            !assigned.emplace(id, bill.category).second)
            throw std::invalid_argument("Invalid or overlapping expense participants");
        auto& p = people.at(id);
        double cost = p.monthlyExpenses.*member;
        if (bill.category == Category::Housing || bill.category == Category::Utilities)
            price = std::max(price, cost);
        else price += cost;

        double w = 0;
        if (strategy == Strategy::Custom && !(bill.customWeights[weights.size()] >= 0 &&
            std::isfinite(bill.customWeights[weights.size()])))
            throw std::invalid_argument("Invalid custom weight");
        if (p.age >= 18) {
            ++adults;
            switch (strategy) {
                case Strategy::Equal: w = 1; break;
                case Strategy::ProportionalToIncome:
                    w = std::max(0., p.monthlyIncome.total() - p.monthlyExpenses.taxes);
                    break;
                case Strategy::SingleProvider: w = bill.providerId == id; break;
                case Strategy::Custom: w = bill.customWeights[weights.size()]; break;
            }
        }
        if (!std::isfinite(w) || w < 0) throw std::invalid_argument("Invalid contribution weight");
        weights.push_back(w);
    }
    bill.amount = bill.fixedAmount.value_or(price);
    double total = std::accumulate(weights.begin(), weights.end(), 0.);
    if (!total && strategy == Strategy::ProportionalToIncome) {
        for (size_t i = 0; i < weights.size(); ++i)
            weights[i] = people[bill.participantIds[i]].age >= 18;
        total = adults;
    }
    if (!std::isfinite(total) || total <= 0 || !std::isfinite(bill.amount) || bill.amount < 0)
        throw std::invalid_argument("Invalid shared bill or missing adult payer");
    for (size_t i = 0; i < weights.size(); ++i) {
        int id = bill.participantIds[i];
        const double share = bill.amount * (weights[i] / total);
        people[id].monthlyExpenses.*member = share;
        shared[id] += share;
    }
}

void transfer(Person& payer, Person& recipient, double amount, MonthlyFlows& flows) {
    flows.supportPaid += amount;
    payer.netSupport -= amount;
    recipient.netSupport += amount;
    payer.householdTransfer -= amount;
    recipient.householdTransfer += amount;
}

void supportMembers(std::vector<Person>& people, const std::vector<Relationship>& links,
                    const FinancialSupportConfig& config, MonthlyFlows& flows, const KeyedRandom& rng, bool independent) {
    using O = SupportObligation;
    std::vector<int> guardians(people.size());
    std::vector<double> budget(people.size());
    for (auto kind : {O::Mandatory, O::Voluntary}) {
        if (kind == O::Voluntary)
            for (auto& p : people) budget[p.id] = std::max(0., available(p)) * config.maxSupportFraction;
        for (const auto& r : links) {
            if (r.supportObligation != kind) continue;
            auto& from = people.at(r.personId);
            auto& to = people.at(r.relatedPersonId);
            if (from.age < 18 || from.id == to.id) continue;
            if (r.type == RelationshipType::Guardian && to.age >= 18) continue;
            if (r.type == RelationshipType::Parent && to.age >= (independent ? 18 : config.dependentAgeLimit)) continue;
            if (kind == O::Mandatory && (r.type == RelationshipType::Parent || r.type == RelationshipType::Guardian) && to.age < 18)
                ++guardians[to.id];
            double limit = std::max(0., available(from));
            if (kind == O::Voluntary) {
                if (rng.uniform(from.id, RandomEvent::Support, to.id) >= config.voluntarySupportProbability) continue;
                limit = std::min(limit, budget[from.id]);
            }
            double payment = std::min(limit, std::max(0., -available(to)));
            transfer(from, to, payment, flows);
            if (kind == O::Voluntary) budget[from.id] -= payment;
        }
    }
    // A dependent's uncovered necessities are an adult liability.
    for (auto& child : people) {
        if (!child.resident() || child.age >= 18 || available(child) >= 0 || guardians[child.id]) continue;
        if (!child.publicCare) throw std::invalid_argument("Dependent has no supporting parent");
        const double grant = -available(child);
        child.monthlyIncome.governmentTransfers += grant;
        flows.publicCare += grant;
    }
    for (const auto& r : links) {
        if (r.supportObligation != O::Mandatory || (r.type != RelationshipType::Parent && r.type != RelationshipType::Guardian)) continue;
        auto& child = people.at(r.relatedPersonId);
        auto& parent = people.at(r.personId);
        if (child.age < 18 && parent.age >= 18 && available(child) < 0)
            transfer(parent, child, -available(child) / guardians[child.id]--, flows);
    }
}

void jointAccounts(Household& home, std::vector<Person>& people, const std::vector<double>& shared,
                   double depositFraction, MonthlyFlows& flows) {
    double required = 0;
    for (int id : home.memberIds)
        required += std::min(shared[id], std::max(0., -available(people[id])));
    double draw = home.sharedSavingsEnabled ? std::min(home.sharedSavings, required) : 0;
    double loan = home.sharedDebtEnabled ? required - draw : 0;
    home.sharedSavings -= draw;
    home.sharedDebt += loan;
    flows.loansIssued += loan;
    auto capacity = [](const Person& p) {
        return std::max(0., p.cashFlow()) *
               std::clamp(p.behavioralCharacteristics.propensityToRepayDebt, 0., 1.);
    };
    double totalCapacity = 0;
    if (home.sharedDebtEnabled && loan == 0 && home.sharedDebt > 0)
        for (int id : home.memberIds)
            if (people[id].age >= 18) totalCapacity += capacity(people[id]);
    double repayment = std::min(totalCapacity, home.sharedDebt);
    home.sharedDebt -= repayment;
    for (int id : home.memberIds) {
        auto& p = people[id];
        if (p.age < 18) continue;
        if (required > 0) {
            double need = std::min(shared[id], std::max(0., -available(p)));
            p.householdTransfer += (draw + loan) * (need / required);
        }
        if (totalCapacity > 0)
            p.monthlyExpenses.debtPayments += repayment * (capacity(p) / totalCapacity);
        if (home.sharedSavingsEnabled && required == 0) {
            double deposit = std::max(0., p.cashFlow()) * depositFraction;
            home.sharedSavings += deposit;
            p.householdTransfer -= deposit;
        }
    }
}
}

// Reuse the settlement split on a household-sized copy for a proposed departure.
std::map<int, double> HouseholdSystem::forecastBills(Household home, const std::vector<Person>& people,
                                                      const std::vector<IndividualExpenses>& standalone) {
    std::map<int, Person> residents;
    for (int id : home.memberIds) {
        residents[id] = people[id];
        residents[id].monthlyExpenses = standalone[id];
    }
    std::set<std::pair<int, Category>> assigned;
    std::map<int, double> shared, required;
    for (auto& bill : home.sharedExpenses) split(bill, home, residents, shared, assigned);
    for (const auto& [id, p] : residents) required[id] = p.monthlyExpenses.essentials() + p.monthlyExpenses.education;
    return required;
}

void HouseholdSystem::settleMonth(std::vector<Person>& people, std::vector<Household>& homes,
        const std::vector<Relationship>& relationships, const HouseholdConfig& config,
        const LivingCosts& costs, const EducationConfig& education, MonthlyFlows& flows, const KeyedRandom& rng,
        const HealthcareConfig& healthcare) {
    for (double p : {config.finance.childCostFraction, config.finance.jointDepositFraction,
                     config.support.maxSupportFraction, config.support.voluntarySupportProbability})
        if (!(p >= 0 && p <= 1)) throw std::invalid_argument("Invalid household fraction");

    std::vector<IndividualExpenses> standalone;
    if (config.independentLiving.enabled) standalone.resize(people.size());
    std::vector<bool> seen(people.size());
    std::vector<double> shared(people.size());
    for (auto& home : homes) {
        double adultIncome = 0;
        if (flows.childcareEnabled) {
            for (int id : home.memberIds) {
                const auto& member = people.at(id);
                if (member.age >= 18) adultIncome += member.monthlyIncome.total();
            }
        }
        for (int id : home.memberIds) {
            auto& p = people.at(id);
            if (p.id != id || seen[id]) throw std::invalid_argument("Invalid household membership");
            seen[id] = true;
            prepareConsumption(p, costs, EducationSystem::tuition(p, education));
            if (p.age < 18) {
                if (flows.childcareEnabled) chargeCare(p, adultIncome, flows);
                auto base = costs.essentials(IncomeBracket::LowIncome);
                p.monthlyExpenses.food = base.food * config.finance.childCostFraction;
                p.monthlyExpenses.transportation = base.transportation * config.finance.childCostFraction;
                p.monthlyExpenses.healthcare = base.healthcare * config.finance.childCostFraction;
            }
            HealthcareSystem::apply(p, healthcare, flows);
            if (config.independentLiving.enabled)
                standalone[p.id] = p.monthlyExpenses;
        }
        double individualHousing = 0;
        for (int id : home.memberIds) individualHousing += people[id].monthlyExpenses.housing;
        std::set<std::pair<int, Category>> assigned;
        for (auto& bill : home.sharedExpenses) split(bill, home, people, shared, assigned);
        for (int id : home.memberIds) individualHousing -= people[id].monthlyExpenses.housing;
        flows.housingCostsAvoided += individualHousing;
    }
    for (size_t i = 0; i < people.size(); ++i)
        if (people[i].resident() != seen[i])
            throw std::invalid_argument("Missing household membership");
    supportMembers(people, relationships, config.support, flows, rng, config.independentLiving.enabled);
    if (config.independentLiving.enabled)
        IndependentLiving::settle(people, homes, relationships, config, flows, rng, standalone);
    for (auto& home : homes)
        jointAccounts(home, people, shared, config.finance.jointDepositFraction, flows);
    for (auto& p : people) if (p.resident()) settlePreparedConsumption(p, flows);
}

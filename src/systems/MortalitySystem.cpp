#include "MortalitySystem.hpp"
#include "HouseholdSystem.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

MortalityConfig MortalityConfig::ssa2023() {
    // Equal-weight mean of male and female annual qx, ages 0..119.
    // https://www.ssa.gov/oact/STATS/table4c6.html (2023 period table)
    return {{
        0.0055700, 0.0004355, 0.0002745, 0.0002185, 0.0001745, 0.0001460, 0.0001260, 0.0001150, 0.0001100, 0.0001090,
        0.0001130, 0.0001255, 0.0001495, 0.0001925, 0.0002575, 0.0003460, 0.0004535, 0.0005710, 0.0006855, 0.0007740,
        0.0008380, 0.0008955, 0.0009455, 0.0009925, 0.0010455, 0.0011020, 0.0011630, 0.0012330, 0.0013080, 0.0013890,
        0.0014815, 0.0015745, 0.0016630, 0.0017480, 0.0018220, 0.0018930, 0.0019640, 0.0020555, 0.0021510, 0.0022600,
        0.0023790, 0.0024975, 0.0026320, 0.0027770, 0.0029260, 0.0030590, 0.0031895, 0.0033415, 0.0035360, 0.0037930,
        0.0040780, 0.0043920, 0.0047355, 0.0051255, 0.0055475, 0.0060115, 0.0065480, 0.0071515, 0.0077645, 0.0084135,
        0.0091300, 0.0098935, 0.0107080, 0.0115550, 0.0124150, 0.0133215, 0.0142270, 0.0151970, 0.0162620, 0.0174735,
        0.0188360, 0.0203840, 0.0221045, 0.0240715, 0.0263020, 0.0288240, 0.0317340, 0.0354290, 0.0392980, 0.0436640,
        0.0484080, 0.0538580, 0.0598200, 0.0663410, 0.0737355, 0.0822160, 0.0919745, 0.1030340, 0.1156110, 0.1294940,
        0.1443170, 0.1603900, 0.1778565, 0.1969605, 0.2176505, 0.2395570, 0.2625205, 0.2861515, 0.3081120, 0.3277635,
        0.3481240, 0.3691465, 0.3907760, 0.4129520, 0.4356065, 0.4595145, 0.4847450, 0.5113730, 0.5394755, 0.5688540,
        0.5972970, 0.6271620, 0.6585200, 0.6914460, 0.7260180, 0.7623190, 0.8004350, 0.8404570, 0.8824800, 0.9266040,
    }};
}

void MortalityConfig::validate() const {
    for (double q : annualProbability)
        if (!(q >= 0 && q <= 1)) throw std::invalid_argument("Annual mortality must be in [0,1]");
}

double MortalityConfig::monthlyProbability(int age) const {
    if (annualProbability.empty()) return 0;
    const double q = annualProbability.at(std::min(size_t(age), annualProbability.size() - 1));
    return q == 1 ? 1 : -std::expm1(std::log1p(-q) / 12);
}

namespace {
using R = RelationshipType;

int priority(R relationship) {
    switch (relationship) {
        case R::Spouse: case R::Partner: return 1;
        case R::Parent: return 2; // outgoing parent link points to a child
        case R::Child: return 3;
        case R::Sibling: return 4;
        case R::ExtendedFamily: return 5;
        default: return 0;
    }
}

void distribute(double cash, double debt, const std::vector<int>& heirs,
                std::vector<Person>& people, MonthlyFlows& flows) {
    const double repayment = std::min(cash, debt);
    flows.loanRepayments += repayment;
    flows.estateRepayments += repayment;
    flows.debtWrittenOff += debt - repayment;
    cash -= repayment;
    if (heirs.empty()) {
        flows.unclaimedEstates += cash;
        return;
    }
    flows.inherited += cash;
    for (int id : heirs) people.at(id).savings += cash / heirs.size();
}

void repairBills(Household& home, const std::vector<Person>& people) {
    for (auto& bill : home.sharedExpenses) {
        auto& ids = bill.participantIds;
        int payer = -1;
        bool weighted = false;
        for (size_t i = ids.size(); i-- > 0;) {
            const auto& p = people.at(ids[i]);
            if (!p.resident()) {
                ids.erase(ids.begin() + i);
                if (!bill.customWeights.empty()) bill.customWeights.erase(bill.customWeights.begin() + i);
            } else if (p.age >= 18) {
                payer = p.id;
                if (!bill.customWeights.empty() && bill.customWeights.at(i) > 0) weighted = true;
            }
        }
        if (payer < 0) {
            ids.clear(); // No adult payer. Keep individual charges.
            continue;
        }
        const auto strategy = bill.contributionStrategy.value_or(home.defaultContributionStrategy);
        if (strategy == ContributionStrategy::SingleProvider &&
            (!bill.providerId || !people.at(*bill.providerId).resident())) bill.providerId = payer;
        if (strategy == ContributionStrategy::Custom && !weighted)
            bill.contributionStrategy = ContributionStrategy::Equal;
    }
    std::erase_if(home.sharedExpenses, [](const auto& bill) { return bill.participantIds.empty(); });
}
}

void MortalitySystem::settle(std::vector<Person>& people, std::vector<Household>& homes,
        std::vector<Relationship>& links, const MortalityConfig& config,
        const KeyedRandom& rng, int month, MonthlyFlows& flows, bool familyPlacement) {
    if (config.annualProbability.empty()) return;
    flows.mortalityEnabled = true;
    // Select everyone before distributing any estate. Same-month decedents cannot inherit.
    std::vector<int> deaths;
    for (auto& p : people) {
        if (!p.resident()) continue;
        double risk = config.monthlyProbability(p.age);
        // Births follow mortality, leaving eleven draws before the first birthday.
        if (p.birthMonth && p.age == 0 && risk < 1)
            risk = -std::expm1(std::log1p(-config.annualProbability.front()) / 11);
        if (rng.uniform(p.id, RandomEvent::Mortality) < risk) {
            p.deathMonth = month;
            deaths.push_back(p.id);
        }
    }
    flows.deaths = static_cast<int>(deaths.size());
    if (deaths.empty()) return;

    std::vector<std::vector<int>> heirs(people.size());
    std::vector<int> best(people.size());
    std::vector<bool> supported(people.size());
    std::vector<int> homeOf, alternateParent;
    if (familyPlacement) {
        homeOf.assign(people.size(), -1);
        alternateParent.assign(people.size(), -1);
        for (size_t i = 0; i < homes.size(); ++i)
            for (int id : homes[i].memberIds) homeOf[id] = static_cast<int>(i);
    }
    for (const auto& link : links) {
        const auto& from = people.at(link.personId);
        const auto& to = people.at(link.relatedPersonId);
        if (!to.resident()) continue;
        if (from.resident()) {
            if (from.age >= 18 && (link.type == R::Parent || link.type == R::Guardian) &&
                link.supportObligation == SupportObligation::Mandatory) {
                if (!familyPlacement || homeOf[from.id] == homeOf[to.id]) supported[to.id] = true;
                else if (link.type == R::Parent && (alternateParent[to.id] < 0 || from.id < alternateParent[to.id]))
                    alternateParent[to.id] = from.id;
            }
            continue;
        }
        const int rank = priority(link.type);
        if (!rank || (best[from.id] && rank > best[from.id])) continue;
        if (rank != best[from.id]) heirs[from.id].clear();
        best[from.id] = rank;
        heirs[from.id].push_back(to.id);
    }
    for (int id : deaths) {
        auto& p = people.at(id);
        flows.estateAssetSales += p.assets;
        distribute(p.savings + p.assets, p.debt, heirs[id], people, flows);
        // Keep the permanent slot and death age without stale earnings or expenses.
        const int age = p.age, birthMonth = p.birthMonth, arrivalMonth = p.arrivalMonth;
        auto parents = std::move(p.parentIds);
        p = Person{};
        p.parentIds = std::move(parents);
        p.id = id;
        p.age = age;
        p.birthMonth = birthMonth;
        p.arrivalMonth = arrivalMonth;
        p.deathMonth = month;
    }
    std::erase_if(links, [&](const auto& link) {
        return !people.at(link.personId).resident() || !people.at(link.relatedPersonId).resident();
    });
    std::vector<std::pair<int,int>> placements;
    for (auto& h : homes) {
        if (!std::erase_if(h.memberIds, [&](int id) { return !people.at(id).resident(); })) continue;
        const auto adult = std::find_if(h.memberIds.begin(), h.memberIds.end(),
                                        [&](int id) { return people[id].age >= 18; });
        if (adult == h.memberIds.end()) {
            distribute(h.sharedSavings, h.sharedDebt, h.memberIds, people, flows);
            h.sharedSavings = h.sharedDebt = 0;
            h.sharedSavingsEnabled = h.sharedDebtEnabled = false;
            h.sharedExpenses.clear();
            for (int id : h.memberIds) {
                if (familyPlacement && alternateParent[id] >= 0)
                    placements.emplace_back(id, alternateParent[id]);
                else people[id].publicCare = true;
            }
        } else {
            repairBills(h, people);
            for (int id : h.memberIds) {
                if (people[id].age >= 18 || supported[id]) continue;
                links.push_back({*adult, id, R::Guardian, SupportObligation::Mandatory});
            }
        }
        if (h.memberIds.size() == 1) h.type = HouseholdType::Single;
    }
    for (auto [child, parent] : placements) {
        auto& old = homes[homeOf[child]];
        auto& dest = homes[homeOf[parent]];
        HouseholdSystem::removeMember(old, child, people);
        HouseholdSystem::addMember(dest, child, people);
        if (dest.type != HouseholdType::Multigenerational) dest.type = HouseholdType::Family;
        people[child].publicCare = false;
    }
    std::erase_if(homes, [](const auto& h) { return h.memberIds.empty(); });
}

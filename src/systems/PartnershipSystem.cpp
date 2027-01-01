#include "PartnershipSystem.hpp"
#include "HouseholdSystem.hpp"
#include <algorithm>
#include <set>

namespace {
using R = RelationshipType;
using H = HouseholdType;

bool couple(R type) { return type == R::Spouse || type == R::Partner; }

void newBills(Household& home, const HouseholdFinanceConfig& config, const KeyedRandom& rng) {
    home.sharedExpenses.clear();
    home.defaultContributionStrategy = ContributionStrategy::Equal;
    if (home.memberIds.size() < 2) return;
    for (auto [category, probability] : config.sharedExpenseProbabilities) {
        if (rng.uniform(home.id, RandomEvent::FamilyBill, static_cast<unsigned>(category)) >= probability) continue;
        auto& bill = home.sharedExpenses.emplace_back();
        bill.category = category;
        bill.participantIds = home.memberIds;
    }
}

struct Residents {
    std::vector<int> home;
    std::vector<bool> unavailable;
    std::vector<std::vector<int>> caregivers;
    std::set<std::pair<int,int>> linked;

    Residents(size_t size, const std::vector<Household>& homes, const std::vector<Relationship>& links, const PartnershipConfig& rules)
        : home(size, -1), unavailable(size), caregivers(size) {
        for (size_t i = 0; i < homes.size(); ++i)
            for (int id : homes[i].memberIds) home[id] = static_cast<int>(i);
        for (const auto& r : links) {
            if (rules.matchingProbability > 0)
                linked.emplace(std::min(r.personId, r.relatedPersonId), std::max(r.personId, r.relatedPersonId));
            if (couple(r.type)) unavailable[r.personId] = true;
            if ((rules.divorceProbability || rules.separationProbability) && (r.type == R::Parent || r.type == R::Guardian))
                caregivers[r.relatedPersonId].push_back(r.personId);
        }
    }
};

void splitHome(int staying, int leaving, std::vector<Person>& people, std::vector<Household>& homes,
               Residents& residents, int& nextHomeId, const HouseholdFinanceConfig& finance, const KeyedRandom& rng) {
    auto& old = homes[residents.home[staying]];
    Household fresh;
    fresh.id = nextHomeId++;
    fresh.memberIds = {leaving};
    const int adults = std::count_if(old.memberIds.begin(), old.memberIds.end(),
                                     [&](int id) { return people[id].age >= 18; });
    for (int id : old.memberIds) {
        if (people[id].age >= 18) continue;
        bool follows = false, hasStayingCarer = false;
        for (int carer : residents.caregivers[id]) {
            if (carer == leaving) follows = true;
            else if (residents.home[carer] == residents.home[id]) hasStayingCarer = true;
        }
        if (follows && !hasStayingCarer) fresh.memberIds.push_back(id);
    }
    // Divide the departing adult's share of each joint account before changing membership.
    double savings = old.sharedSavings / adults, debt = old.sharedDebt / adults;
    old.sharedSavings -= savings;
    old.sharedDebt -= debt;
    people[leaving].savings += savings;
    people[leaving].debt += debt;
    for (int id : fresh.memberIds) {
        HouseholdSystem::removeMember(old, id, people);
        residents.home[id] = static_cast<int>(homes.size());
    }
    old.type = old.memberIds.size() == 1 ? H::Single : H::Family;
    for (int id : old.memberIds)
        for (int parent : people[id].parentIds) {
            if (residents.home[parent] != residents.home[id]) continue;
            for (int grandparent : people[parent].parentIds)
                if (residents.home[grandparent] == residents.home[id]) old.type = H::Multigenerational;
        }
    fresh.type = fresh.memberIds.size() == 1 ? H::Single : H::Family;
    newBills(fresh, finance, rng);
    homes.push_back(std::move(fresh));
}

std::set<int> lineage(int id, const std::vector<Person>& people) {
    std::vector<int> pending{id};
    std::set<int> ancestors;
    while (!pending.empty()) {
        int current = pending.back();
        pending.pop_back();
        if (!ancestors.insert(current).second) continue;
        const auto& parents = people[current].parentIds;
        pending.insert(pending.end(), parents.begin(), parents.end());
    }
    return ancestors;
}

void formCouples(const std::vector<Person>& people, std::vector<Household>& homes, std::vector<Relationship>& links,
                 const Residents& residents, const HouseholdConfig& config, const KeyedRandom& rng, MonthlyFlows& flows) {
    std::vector<std::pair<double,int>> pool;
    for (const auto& home : homes) {
        int adult = -1;
        for (int id : home.memberIds) {
            if (people[id].age < 18) continue;
            if (adult >= 0) { adult = -1; break; }
            adult = id;
        }
        if (adult >= 0 && !residents.unavailable[adult] &&
            rng.uniform(adult, RandomEvent::Match) < config.partnerships.matchingProbability)
            pool.emplace_back(rng.uniform(adult, RandomEvent::MatchOrder), adult);
    }
    std::sort(pool.begin(), pool.end());
    for (size_t i = 1; i < pool.size(); i += 2) {
        auto [a,b] = std::minmax(pool[i-1].second, pool[i].second);
        if (residents.linked.contains({a,b})) continue;
        auto first = lineage(a, people), second = lineage(b, people);
        if (std::any_of(first.begin(), first.end(), [&](int id) { return second.contains(id); })) continue;
        auto& dest = homes[residents.home[a]];
        auto& source = homes[residents.home[b]];
        dest.memberIds.insert(dest.memberIds.end(), source.memberIds.begin(), source.memberIds.end());
        source.memberIds.clear();
        dest.type = dest.memberIds.size() == 2 ? H::Couple : H::Family;
        dest.sharedSavings += source.sharedSavings;
        dest.sharedDebt += source.sharedDebt;
        dest.sharedSavingsEnabled |= source.sharedSavingsEnabled;
        dest.sharedDebtEnabled |= source.sharedDebtEnabled;
        newBills(dest, config.finance, rng);
        const auto support = config.support.supportObligations.at(R::Partner);
        links.push_back({a,b,R::Partner,support});
        links.push_back({b,a,R::Partner,support});
        ++flows.cohabitations;
    }
    std::erase_if(homes, [](const Household& home) { return home.memberIds.empty(); });
}
}

void PartnershipSystem::settle(std::vector<Person>& people, std::vector<Household>& homes,
        std::vector<Relationship>& links, int& nextHomeId, const HouseholdConfig& config,
        const KeyedRandom& rng, MonthlyFlows& flows) {
    const auto& rules = config.partnerships;
    flows.marriagesEnabled = config.monthlyMarriageProbability > 0;
    flows.partnershipsEnabled = rules.enabled();
    Residents residents(people.size(), homes, links, rules);
    std::set<std::pair<int,int>> ended;
    for (auto& r : links) {
        if (!couple(r.type)) continue;
        auto [a,b] = std::minmax(r.personId, r.relatedPersonId);
        if (residents.home[a] < 0 || residents.home[a] != residents.home[b] || people[a].age < 18 || people[b].age < 18)
            continue;
        const bool married = r.type == R::Spouse;
        const double risk = married ? rules.divorceProbability : rules.separationProbability;
        if (rng.uniform(a, RandomEvent::Dissolve, b) < risk) {
            if (r.personId == a) {
                ended.emplace(a,b);
                splitHome(a, b, people, homes, residents, nextHomeId, config.finance, rng);
                if (married) ++flows.divorces;
                else ++flows.separations;
            }
        } else if (!married && rng.uniform(a, RandomEvent::Marriage, b) < config.monthlyMarriageProbability) {
            r.type = R::Spouse;
            r.supportObligation = config.support.supportObligations.at(R::Spouse);
            if (r.personId == a) ++flows.marriages;
        }
    }
    if (!ended.empty())
        std::erase_if(links, [&](const Relationship& r) {
            return couple(r.type) && ended.contains(std::minmax(r.personId, r.relatedPersonId));
        });
    if (rules.matchingProbability > 0) formCouples(people, homes, links, residents, config, rng, flows);
}

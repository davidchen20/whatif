#include "BirthSystem.hpp"
#include <algorithm>
#include <cmath>
#include <set>

void BirthSystem::settle(std::vector<Person>& people, std::vector<Household>& homes,
        std::vector<Relationship>& links, const BirthConfig& births,
        const FinancialSupportConfig& support, const KeyedRandom& rng, int month, MonthlyFlows& flows) {
    using R = RelationshipType;
    flows.birthsEnabled = births.enabled;
    if (!births.enabled || !births.annualProbability) return;
    const double q = births.annualProbability;
    const double probability = q == 1 ? 1 : -std::expm1(std::log1p(-q) / 12);

    // Deaths and household repairs are complete. Each home gets at most one draw.
    struct Arrival {
        Household& home;
        int parent;
        int partner = -1;
        std::set<int> siblings;
    };
    std::vector<Arrival> arrivals;
    for (auto& home : homes) {
        const auto parent = std::find_if(home.memberIds.begin(), home.memberIds.end(), [&](int id) {
            return people[id].age >= 18 && people[id].age <= 44;
        });
        if (parent != home.memberIds.end() && rng.uniform(home.id, RandomEvent::Birth) < probability)
            arrivals.push_back({home, *parent, -1, {}});
    }
    if (arrivals.empty()) return;

    // Index only the selected parents. Resolve both sides before appending new links.
    std::vector<Arrival*> byParent(people.size());
    for (auto& arrival : arrivals) byParent[arrival.parent] = &arrival;
    for (const auto& link : links) {
        if (link.type != R::Spouse && link.type != R::Partner) continue;
        if (auto* arrival = byParent[link.personId]) {
            arrival->partner = link.relatedPersonId;
        }
    }
    for (auto& arrival : arrivals)
        if (arrival.partner >= 0) byParent[arrival.partner] = &arrival;
    for (const auto& link : links)
        if (link.type == R::Parent && byParent[link.personId])
            byParent[link.personId]->siblings.insert(link.relatedPersonId);

    for (auto& [home, parent, partner, siblings] : arrivals) {
        const int id = static_cast<int>(people.size());
        auto& child = people.emplace_back();
        child.id = id;
        child.birthMonth = month;
        child.age = 0;
        child.incomeBracket = child.livingStandard = IncomeBracket::LowIncome;
        ++flows.births;

        home.memberIds.push_back(id);
        if (home.type != HouseholdType::Multigenerational) home.type = HouseholdType::Family;
        for (auto& bill : home.sharedExpenses) {
            bill.participantIds.push_back(id);
            if (!bill.customWeights.empty()) bill.customWeights.push_back(0);
        }

        auto connect = [&](int relative, R forward, R reverse) {
            if (forward == R::Parent) child.parentIds.push_back(relative);
            links.push_back({relative, id, forward, support.supportObligations.at(forward)});
            links.push_back({id, relative, reverse, support.supportObligations.at(reverse)});
        };
        connect(parent, R::Parent, R::Child);
        if (partner >= 0) connect(partner, R::Parent, R::Child);
        for (int sibling : siblings) connect(sibling, R::Sibling, R::Sibling);
    }
}

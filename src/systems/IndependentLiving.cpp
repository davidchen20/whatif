#include "IndependentLiving.hpp"
#include "HouseholdSystem.hpp"
#include <algorithm>
#include <numeric>
#include <utility>

namespace {
using Move = ResidenceHistory::Move;
using R = RelationshipType;

double income(const Person& p) {
    return p.monthlyIncome.wages + p.monthlyIncome.investmentIncome +
           p.monthlyIncome.governmentTransfers - p.monthlyExpenses.taxes;
}

struct Residents {
    std::vector<int> home;
    std::vector<bool> tied;
    std::vector<int> partner;
    Residents(const std::vector<Person>& people, const std::vector<Household>& homes,
              const std::vector<Relationship>& links) : home(people.size(), -1), tied(people.size()), partner(people.size(), -1) {
        for (size_t i = 0; i < homes.size(); ++i)
            for (int id : homes[i].memberIds) home[id] = static_cast<int>(i);
        for (const auto& r : links) {
            if (home[r.personId] != home[r.relatedPersonId]) continue;
            if (r.type == R::Spouse || r.type == R::Partner) partner[r.personId] = r.relatedPersonId;
            if (r.type == R::Spouse || r.type == R::Partner ||
                ((r.type == R::Parent || r.type == R::Guardian) && people[r.relatedPersonId].age < 18))
                tied[r.personId] = true;
        }
    }
    int parentHome(const Person& p, bool resident) const {
        int selected = -1;
        for (int id : p.parentIds)
            if (home[id] >= 0 && (home[id] == home[p.id]) == resident && (selected < 0 || id < selected))
                selected = id;
        return selected < 0 ? -1 : home[selected];
    }
    void updateType(Household& h, const std::vector<Person>& people) const {
        if (h.memberIds.size() <= 1) {
            h.type = HouseholdType::Single;
        } else if (h.memberIds.size() == 2 && partner[h.memberIds.front()] == h.memberIds.back()) {
            h.type = HouseholdType::Couple;
        } else {
            h.type = HouseholdType::Family;
            for (int id : h.memberIds)
                for (int parent : people[id].parentIds)
                    if (home[parent] == home[id] && parentHome(people[parent], true) >= 0)
                        h.type = HouseholdType::Multigenerational;
        }
    }

};

}

void HouseholdSystem::removeMember(Household& home, int id, const std::vector<Person>& people) {
    const auto originalSize = home.memberIds.size();
    std::erase(home.memberIds, id);
    for (auto& bill : home.sharedExpenses) {
        if (bill.participantIds.size() != originalSize) bill.includeReturningResidents = false;
        const auto it = std::find(bill.participantIds.begin(), bill.participantIds.end(), id);
        if (it == bill.participantIds.end()) continue;
        if (!bill.customWeights.empty()) bill.customWeights.erase(bill.customWeights.begin() + (it - bill.participantIds.begin()));
        bill.participantIds.erase(it);
        int provider = -1;
        bool weighted = false;
        for (size_t i = 0; i < bill.participantIds.size(); ++i) {
            int member = bill.participantIds[i];
            if (people[member].age < 18) continue;
            if (provider < 0 || income(people[member]) > income(people[provider]) ||
                (income(people[member]) == income(people[provider]) && member < provider)) provider = member;
            if (!bill.customWeights.empty() && bill.customWeights[i] > 0) weighted = true;
        }
        if (provider < 0) bill.participantIds.clear();
        if (bill.providerId == id) bill.providerId = provider;
        if (!weighted && bill.contributionStrategy.value_or(home.defaultContributionStrategy) == ContributionStrategy::Custom)
            bill.contributionStrategy = ContributionStrategy::Equal;
    }
    std::erase_if(home.sharedExpenses, [](const auto& bill) { return bill.participantIds.empty(); });
    if (home.memberIds.size() == 1) home.type = HouseholdType::Single;
}

void HouseholdSystem::addMember(Household& home, int id, const std::vector<Person>& people) {
    for (auto& bill : home.sharedExpenses) {
        if (!bill.includeReturningResidents || bill.participantIds.size() != home.memberIds.size()) continue;
        if (!bill.customWeights.empty()) {
            double total = 0;
            int count = 0;
            for (size_t i = 0; i < bill.customWeights.size(); ++i)
                if (people[bill.participantIds[i]].age >= 18 && bill.customWeights[i] > 0) {
                    total += bill.customWeights[i];
                    ++count;
                }
            bill.customWeights.push_back(people[id].age < 18 ? 0. : (count ? total / count : 1.));
        }
        bill.participantIds.push_back(id);
    }
    home.memberIds.push_back(id);
}

void IndependentLiving::applyMoves(std::vector<Person>& people, std::vector<Household>& homes,
        const std::vector<Relationship>& links, int& nextHomeId, MonthlyFlows& flows) {
    flows.independentLivingEnabled = true;
    Residents residents(people, homes, links);
    for (auto& p : people) {
        const auto move = std::exchange(p.residence.pending, Move::None);
        const auto funding = std::move(p.residence.fundingParents);
        p.residence.fundingParents.clear();
        if (move == Move::None || !p.resident() || p.age < 18 || residents.tied[p.id]) continue;
        auto& source = homes[residents.home[p.id]];
        if (move == Move::Leave) {
            if (residents.parentHome(p, true) < 0 ||
                std::any_of(funding.begin(), funding.end(), [&](int id) { return !people[id].resident(); })) continue;
            HouseholdSystem::removeMember(source, p.id, people);
            residents.home[p.id] = static_cast<int>(homes.size());
            residents.updateType(source, people);
            auto& dest = homes.emplace_back();
            dest.id = nextHomeId++;
            dest.memberIds.push_back(p.id);
            ++flows.departures;
        } else {
            int dest = residents.parentHome(p, false);
            if (dest < 0 || (source.memberIds.size() == 1 && (source.sharedSavings || source.sharedDebt))) continue;
            HouseholdSystem::removeMember(source, p.id, people);
            HouseholdSystem::addMember(homes[dest], p.id, people);
            residents.home[p.id] = dest;
            residents.updateType(source, people);
            residents.updateType(homes[dest], people);
            ++flows.returnsHome;
        }
        p.residence.movedOut = move == Move::Leave;
        p.residence.shortMonths = 0;
    }
    std::erase_if(homes, [](const Household& h) { return h.memberIds.empty(); });
}

void IndependentLiving::settle(std::vector<Person>& people, const std::vector<Household>& homes,
        const std::vector<Relationship>& links, const HouseholdConfig& config, MonthlyFlows& flows,
        const KeyedRandom& rng, const std::vector<IndividualExpenses>& standalone) {
    const auto n = people.size();
    Residents residents(people, homes, links);
    std::vector<double> gap(n), capacity(n), requested(n), offered(n), received(n), priorPayments(n), priorSupport(n);
    for (auto& p : people) {
        if (!p.resident()) continue;
        auto& history = p.residence;
        history.takeHome[history.nextSample] = income(p);
        history.nextSample = (history.nextSample + 1) % 3;
        history.samples = std::min(history.samples + 1, 3);
        if (p.age < 18) continue;
        const double surplus = income(p) - p.monthlyExpenses.essentials() - p.monthlyExpenses.education;
        gap[p.id] = std::max(0., -surplus - p.netSupport);
        priorSupport[p.id] = p.netSupport;
        priorPayments[p.id] = std::min(0., p.netSupport);
        capacity[p.id] = std::max(0., surplus + std::min(0., p.netSupport)) * config.support.maxSupportFraction;
        for (int parent : p.parentIds) requested[parent] += gap[p.id];
    }
    auto offer = [&](int parent, int child) {
        return requested[parent] > 0 ? gap[child] * std::min(1., capacity[parent] / requested[parent]) : 0.;
    };
    for (const auto& p : people)
        for (int parent : p.parentIds) offered[p.id] += offer(parent, p.id);
    auto remaining = capacity;
    auto forecastGaps = gap;
    auto forecastRequested = requested;
    auto forecastCapacity = capacity;
    for (auto& p : people) {
        if (offered[p.id] <= 0) continue;
        for (int parent : p.parentIds) {
            const double payment = offer(parent, p.id) * std::min(1., gap[p.id] / offered[p.id]);
            remaining[parent] -= payment;
            people[parent].netSupport -= payment;
            people[parent].householdTransfer -= payment;
            p.netSupport += payment;
            p.householdTransfer += payment;
            received[p.id] += payment;
            flows.supportPaid += payment;
        }
    }
    std::map<int, Household> projectedHomes;
    const auto& rules = config.independentLiving;
    for (auto& p : people) {
        auto& h = p.residence;
        if (!p.resident() || p.age < 18 || residents.tied[p.id]) continue;
        if (h.movedOut) {
            h.shortMonths = gap[p.id] > received[p.id] + 1e-8 ? std::min(3, h.shortMonths + 1) : 0;
            if (h.shortMonths == 3 && residents.parentHome(p, false) >= 0 &&
                rng.uniform(p.id, RandomEvent::ReturnHome) < rules.returnProbability) h.pending = Move::Return;
            continue;
        }
        if (h.samples < 3 || residents.parentHome(p, true) < 0 ||
            rng.uniform(p.id, RandomEvent::MoveOut) >= rules.moveOutProbability * (p.isStudent ? rules.studentMultiplier : 1.)) continue;
        const double average = std::accumulate(h.takeHome.begin(), h.takeHome.end(), 0.) / 3;
        const int source = residents.home[p.id];
        Household projected = projectedHomes.contains(source) ? projectedHomes.at(source) : homes[source];
        HouseholdSystem::removeMember(projected, p.id, people);
        auto bills = HouseholdSystem::forecastBills(projected, people, standalone);
        std::map<int, double> adjusted;
        for (const auto& [id, required] : bills) {
            const double revisedCapacity = std::max(0., income(people[id]) + priorPayments[id] - required)
                                        * config.support.maxSupportFraction;
            adjusted[id] = remaining[id] + revisedCapacity - forecastCapacity[id];
        }
        const double solo = standalone[p.id].essentials() + standalone[p.id].education;
        const double committed = forecastCapacity[p.id] - remaining[p.id];
        const double ownCapacity = std::max(0., average + priorPayments[p.id] - solo)
                                 * config.support.maxSupportFraction;
        if (ownCapacity + 1e-8 < committed) continue;
        const double need = std::max(0., solo - average - priorPayments[p.id]);
        // Reprice siblings still at home as well as the applicant. The same proportional
        // rule used for settlement must leave enough support for the proposed move.
        std::map<int, double> revisedGaps, demandChange;
        for (const auto& [id, required] : bills)
            if (people[id].age >= 18)
                revisedGaps[id] = std::max(0., required - income(people[id]) - priorSupport[id]);
        revisedGaps[p.id] = need;
        for (const auto& [id, revised] : revisedGaps)
            for (int parent : people[id].parentIds) demandChange[parent] += revised - forecastGaps[id];
        double available = 0;
        bool preservesCommitments = true;
        std::map<int, double> funds, uncommitted;
        for (int parent : p.parentIds) {
            // Release this child's existing payment while retaining every sibling's commitment.
            const double existing = offered[p.id] > 0 ? offer(parent, p.id) * received[p.id] / offered[p.id] : 0.;
            const double unspent = adjusted.contains(parent) ? adjusted.at(parent) : remaining[parent];
            if (unspent + existing < -1e-8) preservesCommitments = false;
            uncommitted[parent] = std::max(0., unspent + existing);
            const double revisedCapacity = forecastCapacity[parent] + unspent - remaining[parent];
            const double demand = forecastRequested[parent] + demandChange[parent];
            const double proportional = demand > 0 ? need * std::min(1., revisedCapacity / demand) : 0.;
            funds[parent] = std::min(uncommitted[parent], std::max(0., proportional));
            available += funds[parent];
        }
        if (!preservesCommitments || need > available + 1e-8) continue;
        h.pending = Move::Leave;
        forecastCapacity[p.id] = ownCapacity;
        remaining[p.id] = ownCapacity - committed;
        for (const auto& [id, revised] : revisedGaps) forecastGaps[id] = revised;
        for (const auto& [id, change] : demandChange) forecastRequested[id] += change;
        projectedHomes[source] = std::move(projected);
        for (const auto& [id, balance] : adjusted) {
            forecastCapacity[id] += balance - remaining[id];
            remaining[id] = balance;
        }
        for (const auto& [parent, balance] : funds) {
            const double pledge = available > 0 ? need * balance / available : 0.;
            remaining[parent] = uncommitted[parent] - pledge;
            if (pledge > 0) h.fundingParents.push_back(parent);
        }
    }
}

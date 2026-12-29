#include "HouseholdGenerator.hpp"
#include "PopulationGenerator.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>

namespace {
using H = HouseholdType;
using R = RelationshipType;
using C = ContributionStrategy;

void probability(double p) {
    if (!(p >= 0 && p <= 1)) throw std::invalid_argument("Expected household probability in [0,1]");
}

void distribution(const auto& weights) {
    double total = 0;
    for (auto [key, weight] : weights) {
        probability(weight);
        total += weight;
    }
    if (std::abs(total - 1) > 1e-9)
        throw std::invalid_argument("Household distribution must sum to one");
}

double band(const std::map<int, double>& table, int value) {
    auto end = table.upper_bound(value);
    return end == table.begin() ? 0 : std::prev(end)->second;
}

// Spread a gap band's probability across its years before conditioning on ages.
double gapWeight(const std::map<int, double>& table, int gap, int maxGap) {
    auto end = table.upper_bound(gap);
    if (end == table.begin() || gap > maxGap) return 0;
    auto [start, mass] = *std::prev(end);
    int last = end == table.end() ? maxGap : std::min(maxGap, end->first - 1);
    return mass / (last - start + 1);
}

auto sample(const auto& table, std::mt19937& rng) {
    double total = 0;
    for (auto [key, w] : table) total += w;
    if (!(total > 0)) throw std::invalid_argument("No compatible household choices");
    double draw = std::uniform_real_distribution<double>(0, total)(rng);
    for (auto [key, w] : table)
        if ((draw -= w) < 0) return key;
    return table.rbegin()->first;
}

struct Layout {
    H type;
    int size;
    int children;
    double mass;
};

// Fit the size and type margins together, respecting structural zeros (e.g. no
// three-person couples). Incompatible margins remain soft targets.
std::vector<Layout> layouts(const HouseholdCompositionConfig& c, int size) {
    std::vector<Layout> plans;
    for (auto [n, share] : c.householdSizeDistribution) {
        if (n < 1) throw std::invalid_argument("Invalid household size");
        if (n > size || !share) continue;
        for (auto [type, rate] : c.householdTypeDistribution) {
            if (!rate) continue;
            if ((type == H::Single && n == 1) || (type == H::Couple && n == 2) ||
                (type == H::Roommates && n >= 2))
                plans.push_back({type, n, 0, share * rate});
            if (type != H::Family && type != H::Multigenerational) continue;
            for (auto [kids, p] : c.childrenDistribution) {
                if (p && n >= 2 && kids < n &&
                    (type == H::Family || (kids > 0 && n - kids >= 2)))
                    plans.push_back({type, n, kids, share * rate * p});
            }
        }
    }
    return plans;
}

void fit(std::vector<Layout>& plans, const HouseholdCompositionConfig& c, double minorShare) {
    for (int pass = 0; pass < 150; ++pass) {
        double children = 0, people = 0;
        for (auto& p : plans) {
            children += p.mass * p.children;
            people += p.mass * p.size;
        }
        // Tilt child counts gradually, retaining relative weights for compatible layouts.
        if (children > 0 && minorShare > 0) {
            double adjustment = std::clamp(std::log(minorShare * people / children), -.25, .25);
            for (auto& p : plans) p.mass *= std::exp(adjustment * std::min(p.children, 10));
        }
        std::map<H, double> types;
        std::map<int, double> sizes;
        for (auto& p : plans) types[p.type] += p.mass;
        for (auto& p : plans) {
            p.mass *= c.householdTypeDistribution.at(p.type) / types[p.type];
            sizes[p.size] += p.mass;
        }
        for (auto& p : plans) p.mass *= c.householdSizeDistribution.at(p.size) / sizes[p.size];
    }
}

// Reweight ages toward underrepresented decades as each household is built.
struct Ages {
    std::vector<double> target;
    std::array<int, 9> used{};
    int size;

    Ages(const PopulationConfig& c, int count) : size(count) {
        double sum = std::accumulate(c.ageWeights.begin(), c.ageWeights.end(), 0.);
        if (c.maxAge < 80 || !(sum > 0) || !std::isfinite(sum))
            throw std::invalid_argument("Invalid household age distribution");
        for (int a = 0; a <= c.maxAge; ++a) {
            double mass = c.ageWeights[std::min(a / 10, 8)] / sum;
            if (mass < 0) throw std::invalid_argument("Negative age weight");
            target.push_back(mass / (a < 80 ? 10 : c.maxAge - 79));
        }
    }

    int pick(int low, int high, std::mt19937& rng, auto factor) {
        std::vector<std::pair<int, double>> weights;
        for (int a = low; a <= high; ++a) {
            int b = std::min(a / 10, 8);
            double expected = target[a] * size * (b == 8 ? target.size() - 80 : 10);
            double w = target[a] * factor(a) * std::max(.01, 1 - used[b] / (expected + .01));
            if (w > 0) weights.emplace_back(a, w);
        }
        int age = sample(weights, rng);
        ++used[std::min(age / 10, 8)];
        return age;
    }
};

void allocate(Household& home, std::vector<Person>& people, double jointFraction) {
    auto& first = people.at(home.memberIds.front());
    const int adults = std::count_if(home.memberIds.begin(), home.memberIds.end(),
                                     [&](int id) { return people[id].age >= 18; });
    home.sharedSavings = home.sharedSavingsEnabled ? first.savings * jointFraction : 0;
    home.sharedDebt = home.sharedDebtEnabled ? first.debt * jointFraction : 0;
    const double savings = (first.savings - home.sharedSavings) / adults;
    const double debt = (first.debt - home.sharedDebt) / adults;
    for (int id : home.memberIds) {
        if (people[id].age < 18) continue;
        people[id].savings = savings;
        people[id].debt = debt;
    }
}
}

HouseholdPopulation HouseholdGenerator::generate(int size, unsigned seed, const ScenarioConfig& config) {
    if (size < 0) throw std::invalid_argument("Negative population size");
    const auto& [c, f, support] = config.households;
    for (const auto* d : {&c.householdSizeDistribution, &c.childrenDistribution,
                          &c.partnerAgeGapDistribution, &c.parentAgeGapDistribution})
        distribution(*d);
    distribution(c.householdTypeDistribution);
    if (c.parentAgeGapDistribution.begin()->first < 18 || c.partnerAgeGapDistribution.begin()->first < 0 ||
        c.childrenDistribution.begin()->first < 0)
        throw std::invalid_argument("Invalid household age gap or child count");
    if (support.dependentAgeLimit < 18 ||
        !support.supportObligations.contains(R::Parent) ||
        support.supportObligations.at(R::Parent) != SupportObligation::Mandatory)
        throw std::invalid_argument("Dependent children require parental support through age 17");
    for (auto [age, rate] : c.marriageRateByAge) probability(rate);
    for (auto [category, rate] : f.sharedExpenseProbabilities) probability(rate);
    for (double p : {c.partnerEducationMatch, c.familyEducationMatch, c.partnerWageCorrelation,
                     f.sharedSavingsProbability, f.sharedDebtProbability, f.jointBalanceFraction,
                     support.maxSupportFraction, support.voluntarySupportProbability}) probability(p);
    for (auto [type, mass] : c.householdTypeDistribution) {
        if (!mass) continue;
        if (!f.contributionStrategyDistribution.contains(type))
            throw std::invalid_argument("Missing contribution strategies");
        distribution(f.contributionStrategyDistribution.at(type));
    }

    auto plans = layouts(c, size);
    HouseholdPopulation result;
    std::vector<PopulationGenerator::Profile> profiles;
    std::seed_seq structureSeed{seed, 6u}, financeSeed{seed, 7u};
    std::mt19937 rng(structureSeed), finance(financeSeed);
    Ages ages(config.population, size);
    auto parentGap = [&](int gap) { return gap >= 18 ? gapWeight(c.parentAgeGapDistribution, gap, config.population.maxAge) : 0.; };
    auto any = [](int) { return 1.; };
    auto link = [&](int from, int to, R role) {
        auto obligation = support.supportObligations.at(role);
        if (role == R::Parent && profiles[to].age >= support.dependentAgeLimit)
            obligation = SupportObligation::None;
        result.relationships.push_back({from, to, role, obligation});
    };
    auto connect = [&](int a, int b, R type, R reverse) {
        link(a, b, type);
        link(b, a, reverse);
    };

    const int oldest = config.population.maxAge;
    std::vector<double> childMass(oldest + 1), elderMass(oldest + 1), partnerMass(oldest + 1);
    for (int a = 18; a <= oldest; ++a) {
        for (int b = 0; b < 18; ++b)
            childMass[a] += ages.target[b] * parentGap(a - b);
        for (int b = 18; b <= oldest; ++b) {
            elderMass[a] += ages.target[b] * parentGap(b - a);
            partnerMass[a] += ages.target[b] * gapWeight(c.partnerAgeGapDistribution, std::abs(a - b), oldest - 18);
        }
    }

    std::erase_if(plans, [&](const Layout& plan) {
        for (int a = 18; a <= oldest; ++a) {
            if (!ages.target[a] || (plan.children && !childMass[a])) continue;
            if (plan.type == H::Multigenerational && !elderMass[a]) continue;
            if (plan.type == H::Couple && !partnerMass[a]) continue;
            return false;
        }
        return true;
    });
    fit(plans, c, std::accumulate(ages.target.begin(), ages.target.begin() + 18, 0.));
    // Keep only choices that leave a representable remainder.
    std::vector<bool> possible(size + 1, false);
    possible[0] = true;
    for (int i = 1; i <= size; ++i)
        for (auto& p : plans)
            if (p.size <= i && possible[i - p.size]) { possible[i] = true; break; }
    if (!possible[size]) throw std::invalid_argument("Household sizes cannot fill population");

    for (int remaining = size; remaining > 0;) {
        std::vector<std::pair<int, double>> choices;
        for (int i = 0; i < static_cast<int>(plans.size()); ++i) {
            const auto& p = plans[i];
            if (p.size <= remaining && possible[remaining - p.size])
                choices.emplace_back(i, p.mass);
        }
        const auto& plan = plans[sample(choices, rng)];
        const auto type = plan.type;
        const int n = plan.size, kids = plan.children;
        remaining -= n;
        Household& h = result.households.emplace_back();
        h.id = static_cast<int>(result.households.size()) - 1;
        h.type = type;
        const bool multi = type == H::Multigenerational;
        const int adults = n - kids;
        const int first = static_cast<int>(profiles.size());
        auto add = [&](int age, int reference = -1, bool partner = false) {
            int id = static_cast<int>(profiles.size());
            h.memberIds.push_back(id);
            profiles.push_back({age, reference, reference < 0 ? 0 :
                (partner ? c.partnerEducationMatch : c.familyEducationMatch),
                partner ? c.partnerWageCorrelation : 0, id == first});
            return id;
        };
        int age = ages.pick(18, oldest, rng, [&](int a) {
            return (kids ? childMass[a] : 1.) * (multi ? elderMass[a] : 1.) *
                   (type == H::Couple ? partnerMass[a] : 1.);
        });
        add(age);
        if (multi) {
            int elder = ages.pick(18, oldest, rng, [&](int b) { return parentGap(b - age); });
            connect(add(elder, first), first, R::Parent, R::Child);
        }
        int partner = -1;
        if (type == H::Couple || (kids && adults > 1 + multi && partnerMass[age] > 0)) {
            int other = ages.pick(18, oldest, rng, [&](int b) {
                return gapWeight(c.partnerAgeGapDistribution, std::abs(b - age), oldest - 18);
            });
            partner = add(other, first, true);
            R role = std::bernoulli_distribution(band(c.marriageRateByAge, age))(rng)
                ? R::Spouse : R::Partner;
            connect(first, partner, role, role);
        }
        while (static_cast<int>(h.memberIds.size()) < adults) {
            bool unrelated = type == H::Roommates;
            int id = add(ages.pick(18, oldest, rng, any), unrelated ? -1 : first);
            R role = unrelated ? R::Roommate : R::ExtendedFamily;
            for (int prior = first; prior < id; ++prior) connect(prior, id, role, role);
        }
        for (int k = 0; k < kids; ++k) {
            int childAge = ages.pick(0, 17, rng, [&](int b) { return parentGap(age - b); });
            int child = add(childAge, first);
            connect(first, child, R::Parent, R::Child);
            if (partner >= 0 && parentGap(profiles[partner].age - childAge))
                connect(partner, child, R::Parent, R::Child);
            if (multi) connect(first + 1, child, R::ExtendedFamily, R::ExtendedFamily);
            for (int sibling = first + adults; sibling < child; ++sibling)
                connect(sibling, child, R::Sibling, R::Sibling);
        }

        h.defaultContributionStrategy = sample(f.contributionStrategyDistribution.at(type), finance);
        if (n == 1) continue;
        h.sharedSavingsEnabled = std::bernoulli_distribution(f.sharedSavingsProbability)(finance);
        h.sharedDebtEnabled = std::bernoulli_distribution(f.sharedDebtProbability)(finance);
        for (auto [category, rate] : f.sharedExpenseProbabilities) {
            if (!std::bernoulli_distribution(rate)(finance)) continue;
            auto& expense = h.sharedExpenses.emplace_back();
            expense.category = category;
            expense.participantIds = h.memberIds;
            if (h.defaultContributionStrategy == C::Custom) {
                auto weights = f.customWeightsBySize.find(n);
                if (weights == f.customWeightsBySize.end() || weights->second.size() != h.memberIds.size())
                    throw std::invalid_argument("Missing custom contribution weights for household size");
                expense.customWeights = weights->second;
            }
            if (h.defaultContributionStrategy == C::SingleProvider) expense.providerId = first;
        }
    }
    result.people = PopulationGenerator::generateProfiles(size, seed, config.population,
                                                           config.employment, profiles);
    for (auto& home : result.households) allocate(home, result.people, f.jointBalanceFraction);
    return result;
}

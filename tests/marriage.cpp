#include "simulation/Simulation.hpp"
#include "simulation/KeyedRandom.hpp"
#include "systems/TaxSystem.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

int main() {
    using R = RelationshipType;
    PolicyConfig policy;
    policy.tax.model = IncomeTaxModel::Federal2026;
    for (double rate : {0., .35, 1.}) {
        HouseholdConfig config;
        config.monthlyMarriageProbability = rate;
        config.support.supportObligations[R::Spouse] = SupportObligation::None;
        Simulation sim;
        sim.initializePopulation(500, 42, {}, {}, {}, {}, config);
        sim.updatePolicy(policy);
        for (int month = 1; month <= 2; ++month) {
            const auto opening = sim.relationships();
            sim.step();
            const auto& closing = sim.relationships();
            check(opening.size() == closing.size(), "Marriage changed the number of links");
            int marriages = 0;
            for (size_t i = 0; i < opening.size(); ++i) {
                const auto& before = opening[i];
                const auto& after = closing[i];
                const auto [a, b] = std::minmax(before.personId, before.relatedPersonId);
                bool marries = before.type == R::Partner &&
                    KeyedRandom(42, month).uniform(a, RandomEvent::Marriage, b) < rate;
                check(before.personId == after.personId && before.relatedPersonId == after.relatedPersonId,
                      "Marriage changed relationship endpoints");
                check(after.type == (marries ? R::Spouse : before.type), "Incorrect relationship type");
                check(after.supportObligation == (marries ? SupportObligation::None : before.supportObligation),
                      "Incorrect support obligation");
                if (marries && a == before.personId) {
                    ++marriages;
                    const auto& first = sim.people()[a];
                    const auto& second = sim.people()[b];
                    double joint = TaxSystem::accruedTax(first.yearToDateIncome + second.yearToDateIncome,
                                                         month, FilingStatus::MarriedJoint, policy);
                    check(std::abs(first.yearToDateTax + second.yearToDateTax - joint) < 1e-8,
                          "Newly married couple did not file jointly");
                }
            }
            check(sim.monthlyHistory().back().marriages == marriages, "Incorrect marriage count");
            if (rate == .35) check(marriages > 0, "Fixture missing new marriages");
        }
    }
}

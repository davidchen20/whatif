#include "simulation/Simulation.hpp"
#include <stdexcept>
#include <unordered_set>

namespace {
void validateCohort(double annualDeathRisk, int months) {
    constexpr int opening = 240;
    Simulation sim;
    sim.initializePopulation(opening, 42, {}, {}, {}, {}, HouseholdConfig{},
                             MortalityConfig{{annualDeathRisk}});
    int previous = opening;
    for (int month = 1; month <= months; ++month) {
        sim.step();
        std::unordered_set<int> residents, members;
        for (const auto& person : sim.people()) {
            if (!person.resident()) continue;
            if (person.age < 0 || !residents.insert(person.id).second)
                throw std::runtime_error("Invalid resident age or repeated person ID");
        }
        for (const auto& home : sim.households())
            for (int id : home.memberIds)
                if (!members.insert(id).second)
                    throw std::runtime_error("Duplicate household membership");
        if (members != residents)
            throw std::runtime_error("Household roster differs from resident population");
        int count = static_cast<int>(residents.size());
        if (previous - sim.monthlyFlows().deaths != count)
            throw std::runtime_error("Closed cohort population balance failed");
        if ((annualDeathRisk == 0 && count != opening) || (annualDeathRisk == 1 && count != 0))
            throw std::runtime_error("Unexpected survival at mortality boundary");
        previous = count;
    }
}
}

int main() {
    validateCohort(0, 600);
    validateCohort(.02, 600);
    validateCohort(1, 12);
}

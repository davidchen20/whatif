#include "simulation/Simulation.hpp"
#include "simulation/KeyedRandom.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

Simulation family(const MortalityConfig& mortality = {}) {
    PopulationConfig population;
    population.ageWeights = {0, 0, 1}; // One adult in their twenties.
    EmploymentConfig jobs;
    jobs.transitionsByAge[16].directHire = 1;
    Simulation sim;
    sim.initializePopulation(1, 42, population, jobs, {}, {}, HouseholdConfig{}, mortality, {true, 1});
    PolicyConfig policy;
    policy.ubiEnabled = true;
    policy.monthlyUBI = 500;
    policy.unemploymentBenefitsEnabled = false;
    sim.updatePolicy(policy);
    return sim;
}

void decemberBirthday() {
    auto sim = family();
    sim.run(12);
    // One birth per month, so December has ID 12. Look up by ID after each step
    // because later arrivals can reallocate the population.
    auto child = [&]() -> const Person& { return sim.people().at(12); };
    check(child().birthMonth == 12, "Missing December birth");
    const auto parents = child().parentIds;
    const auto homeId = sim.households().front().id;
    for (int elapsed = 0; elapsed <= 18 * 12; ++elapsed) {
        const auto& p = child();
        check(p.age == elapsed / 12, "Age changed off anniversary");
        if (p.age < 5) check(!p.isStudent, "Premature school entry");
        if (elapsed == 60)
            check(p.isStudent && p.pursuingEducation == EducationLevel::Primary && p.monthsInProgram == 1,
                  "School entry did not coincide with fifth birthday");
        if (p.age < 16) check(!p.isEmployed() && p.monthlyIncome.wages == 0, "Premature labor entry");
        if (elapsed == 192) check(p.isEmployed() && p.monthlyIncome.wages > 0, "Missed age-16 labor entry");
        check(p.monthlyIncome.governmentTransfers == (p.age >= 18 ? 500 : 0), "UBI age threshold");
        if (p.age == 18) {
            const auto& home = sim.households().front();
            check(home.id == homeId && std::count(home.memberIds.begin(), home.memberIds.end(), p.id) == 1,
                  "Birthday changed household membership");
            check(parents == std::vector<int>{0} && p.parentIds == parents, "Lost parent at adulthood");
        }
        if (elapsed < 216) sim.step();
    }
}

void infantMortality() {
    auto sim = family({{1, 0}});
    sim.step();
    check(sim.people()[1].alive(), "Mortality applied in birth month");
    sim.step();
    check(sim.people()[1].deathMonth == 2 && sim.people()[1].birthMonth == 1 &&
          sim.people()[2].alive(), "Infant death timing or permanent identity");

    auto birthday = family({{0, 1, 0}});
    birthday.run(12);
    check(birthday.people()[1].alive(), "Age-one mortality applied too early");
    birthday.step();
    check(birthday.people()[1].deathMonth == 13 && birthday.people()[2].alive(),
          "Mortality schedule did not advance on birthday");

    // Check a nontrivial annual risk against all eleven infant exposures.
    auto cohort = family({{.5, 0}});
    cohort.run(36);
    const double risk = 1 - std::pow(.5, 1. / 11);
    for (int id = 1; id <= 25; ++id) {
        int death = 0;
        for (int month = id + 1; month < id + 12; ++month)
            if (KeyedRandom(42, month).uniform(id, RandomEvent::Mortality) < risk) {
                death = month;
                break;
            }
        check(cohort.people()[id].deathMonth == death, "Incorrect infant exposure");
    }
}
}

int main() {
    decemberBirthday();
    infantMortality();
}

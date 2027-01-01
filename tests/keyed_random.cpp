#include "simulation/KeyedRandom.hpp"
#include "simulation/Simulation.hpp"
#include "systems/EmploymentSystem.hpp"
#include "systems/SocialSecuritySystem.hpp"
#include <algorithm>
#include <stdexcept>

namespace {
using E = RandomEvent;
// First 53 bits of the Philox4x32-10 all-zero reference block.
static_assert(KeyedRandom(0, 0).uniform(0, E{}) ==
              ((0x6627e8d5ULL << 21) | (0xe169c58du >> 11)) * 0x1p-53);

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void draws() {
    const KeyedRandom rng(42, 3);
    const auto u = rng.uniform(7, E::Support, 5);
    check(u == KeyedRandom(42, 3).uniform(7, E::Support, 5), "Replay mismatch");
    check(u != KeyedRandom(43, 3).uniform(7, E::Support, 5) &&
          u != KeyedRandom(42, 4).uniform(7, E::Support, 5) &&
          u != rng.uniform(8, E::Support, 5) && u != rng.uniform(7, E::Support, 6) &&
          u != rng.uniform(7, E::PriorWork, 5), "Ignored key field");

    constexpr int n = 100000;
    double sum = 0, squares = 0;
    int hits = 0;
    for (int id = 0; id < n; ++id) {
        const double x = rng.uniform(id, E::Medical);
        check(x >= 0 && x < 1, "Uniform outside [0,1)");
        hits += x < .25;
        const double z = rng.normal(id, E::MedicalCost);
        sum += z;
        squares += z * z;
    }
    check(std::abs(hits - n / 4) < 800, "Occurrence frequency");
    check(std::abs(sum / n) < .02 && std::abs(squares / n - 1) < .03, "Normal moments");
}

void pairedShocks() {
    Simulation a, b;
    PopulationConfig adults;
    adults.ageWeights = {0, 0, 0, 1};
    a.initializePopulation(100, 123, adults, {}, {}, {1, .5, 0});
    b.initializePopulation(100, 123, adults, {}, {}, {0, .5, 0});
    int repairs = 0;
    double previous = 0;
    for (int month = 1; month <= 12; ++month) {
        a.step();
        b.step();
        const double medical = a.people().front().medicalShock;
        check(medical > 0 && medical != previous, "Medical draw reused across months");
        previous = medical;
        for (const auto& p : a.people()) {
            const auto& other = b.people().at(p.id);
            const double repair = other.monthlyExpenses.unexpected;
            repairs += repair > 0;
            check(other.medicalShock == 0 && p.monthlyExpenses.unexpected == p.medicalShock + repair,
                  "Changing medical events shifted repair occurrence or cost");
        }
    }
    check(repairs > 0 && repairs < 1200, "Missing repair variation");
}

void orderAndEligibility() {
    std::vector<Person> a(50);
    for (int i = 0; i < 50; ++i) {
        a[i].id = i;
        a[i].age = 60;
        a[i].employmentStatus = EmploymentStatus::Unemployed;
    }
    auto b = a;
    std::reverse(b.begin(), b.end());
    b.pop_back(); // Skip person zero entirely.
    EmploymentConfig jobs;
    jobs.monthlyJobFindingProbability = 1;
    for (auto* people : {&a, &b}) {
        SocialSecuritySystem::initialize(*people, {}, jobs, 42);
        for (auto& p : *people)
            EmploymentSystem::updateEmployment(p, jobs, KeyedRandom(42, 1));
    }
    for (const auto& p : b) {
        const auto& q = a.at(p.id);
        check(p.isEmployed() && p.hourlyWage == q.hourlyWage && p.weeklyWorkHours == q.weeklyWorkHours,
              "Hiring changed with traversal");
        check(p.earnings.highestYears == q.earnings.highestYears && p.earnings.credits == q.earnings.credits,
              "Career history changed with traversal");
    }
}
}

int main() {
    draws();
    pairedShocks();
    orderAndEligibility();
}

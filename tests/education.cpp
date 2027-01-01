#include "systems/EducationSystem.hpp"
#include "systems/EmploymentSystem.hpp"
#include "simulation/Simulation.hpp"
#include <stdexcept>

namespace {
using E = EducationLevel;
void check(bool result, const char* message) {
    if (!result) throw std::runtime_error(message);
}

void testPathways() {
    KeyedRandom rng{42, 1};
    EducationConfig config;
    for (auto& [level, program] : config.programs) program.monthlyDropoutProbability = 0;
    for (E destination : {E::Vocational, E::Associate, E::Doctorate, E::Professional}) {
        Person p;
        p.age = 5;
        EducationSystem::initializeStudent(p);
        const bool university = destination == E::Doctorate || destination == E::Professional;
        config.pathways[E::HighSchool] = {{university ? E::Bachelor : destination, 1}};
        config.pathways[E::Bachelor] = {{destination == E::Doctorate ? E::Master : E::Professional, 1}};
        config.pathways[E::Master] = {{E::Doctorate, 1}};
        config.validate();
        for (int i = 0; i < 13 * 12; ++i) EducationSystem::finishMonth(p, config, rng);
        check(p.education == E::HighSchool && p.monthsInProgram == 0, "School duration");
        for (int i = 0; i < 4 && p.isStudent; ++i) {
            E pursuing = p.pursuingEducation;
            E previous = p.education;
            for (int m = 1; m < config.programs.at(pursuing).months; ++m)
                EducationSystem::finishMonth(p, config, rng);
            check(p.education == previous, "Premature degree");
            EducationSystem::finishMonth(p, config, rng);
            check(p.education == pursuing, "Missing degree");
        }
        check(!p.isStudent && p.education == destination && p.pursuingEducation == E::None,
              "Wrong final qualification");
    }
}

void testDropoutAndTuition() {
    EducationConfig config;
    config.pathways[E::HighSchool] = {{E::Bachelor, 1}};
    config.programs.at(E::HighSchool).monthlyDropoutProbability = 0;
    config.programs.at(E::Bachelor) = {48, 1, 600};
    PopulationConfig teens;
    teens.ageWeights = {0, 1};
    teens.initialLaborForceParticipation = 0;
    EmploymentConfig jobs;
    jobs.monthlyStartSearchingProbability = 0;
    Simulation sim;
    sim.initializePopulation(200, 42, teens, jobs, config, FinancialShockConfig{0, 0, 0});
    sim.run(12);
    int count = 0;
    for (const auto& p : sim.people()) {
        if (p.age != 18) continue;
        ++count;
        check(p.pursuingEducation == E::Bachelor && p.monthlyExpenses.education == 0,
              "Tuition charged before enrollment");
    }
    check(count > 0, "Missing student cohort");
    sim.step();
    for (const auto& p : sim.people()) {
        if (p.age != 18) continue;
        check(!p.isStudent && p.education == E::HighSchool && p.monthsInProgram == 0,
              "College dropout lost diploma");
        check(p.monthlyExpenses.education == 600 && p.debt == 1150 + 600, "Tuition financing");
    }
    sim.step();
    for (const auto& p : sim.people())
        if (p.age == 18) check(p.monthlyExpenses.education == 0, "Tuition after dropout");

    Person p;
    p.age = 16;
    p.employmentStatus = EmploymentStatus::Employed;
    EducationSystem::initializeStudent(p);
    KeyedRandom rng{9, 1};
    config.programs.at(E::HighSchool).monthlyDropoutProbability = 1;
    EducationSystem::finishMonth(p, config, rng);
    check(!p.isStudent && p.education == E::SomeHighSchool && p.isEmployed(),
          "High school dropout should keep job without diploma");
}

void testEmploymentEffects() {
    EmploymentConfig jobs;
    jobs.educationEffects[E::Bachelor] = {1.5, 2, 0};
    jobs.monthlyJobFindingProbability = 0.5;
    jobs.monthlyJobLossProbability = 1;
    jobs.wageLogStdDev = 0;
    Person p;
    p.education = E::Bachelor;
    p.employmentStatus = EmploymentStatus::Unemployed;
    KeyedRandom rng{7, 1};
    EmploymentSystem::updateEmployment(p, jobs, rng);
    check(p.hourlyWage == 1.5 * jobs.medianHourlyWage, "Degree wage multiplier");
    EmploymentSystem::updateEmployment(p, jobs, rng);
    check(p.isEmployed(), "Degree job loss multiplier");
}
}

int main() {
    testPathways();
    testDropoutAndTuition();
    testEmploymentEffects();
    EducationConfig invalid;
    invalid.pathways[E::HighSchool].push_back({E::Bachelor, 1});
    try { invalid.validate(); }
    catch (const std::invalid_argument&) { return 0; }
    throw std::runtime_error("Invalid enrollment probabilities accepted");
}

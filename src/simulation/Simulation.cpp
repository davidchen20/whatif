#include "Simulation.hpp"
#include "../generators/PopulationGenerator.hpp"

void Simulation::initializePopulation(int populationSize, unsigned int seed, const PopulationConfig& config) {
    population = PopulationGenerator::generate(populationSize, seed, config);
    currentMonth = 0;
    flows = {};
}

void Simulation::step() {
    flows = {};
    for (Person& p : population) {
        // Calculate employment income
        if (p.employmentStatus == EmploymentStatus::Employed) {
            p.monthlyIncome.wages =
                p.hourlyWage * p.weeklyWorkHours * (52.0 / 12.0);
        } else {
            p.monthlyIncome.wages = 0.0;
        }

        // Calculate income tax (temporary flat tax)
        p.monthlyExpenses.taxes = p.monthlyIncome.total() * 0.20;

        settleConsumption(p, costs, flows);

        // Accumulate work experience
        if (p.isEmployed()) {
            p.yearsOfExperience += 1.0 / 12.0;
        }

        // Update age (simplified)
        if ((currentMonth + 1) % 12 == 0) {
            p.age++;
        }
    }

    currentMonth++;
}

void Simulation::run(int months) {
    for (int i = 0; i < months; i++) {
        step();
    }
}

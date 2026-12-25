#include "Simulation.hpp"

void Simulation::initializePopulation(int populationSize, unsigned int seed) {
    population.clear();
    population.resize(populationSize);
    
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> real_dist(0., 1.);

    for (int i = 0; i < populationSize; i++) {
        Person& p = population[i];

        p.id = i;
        p.behavioralCharacteristics.propensityToConsume = real_dist(gen);
        p.behavioralCharacteristics.riskTolerance = real_dist(gen);
        p.behavioralCharacteristics.mobility = real_dist(gen);
    }
}

void Simulation::step() {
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

        // Update financial state
        double cashFlow = p.cashFlow();

        if (p.savings + cashFlow >= 0.0) {
            p.savings += cashFlow;
        } else {
            p.debt += -(p.savings + cashFlow);
            p.savings = 0.0;
        }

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
#pragma once

#include "agents/Person.hpp"
#include "config/EmploymentConfig.hpp"
#include <stdexcept>
#include <cmath>
#include "simulation/KeyedRandom.hpp"
#include <vector>

class EmploymentSystem {
    public:
        static void updateEmployment(Person& person, const EmploymentConfig& config, const KeyedRandom& rng);

        static void updateLaborForceParticipation(Person& person, const EmploymentConfig& config, const KeyedRandom& rng);

        static void updateRetirement(Person& person, const EmploymentConfig& config, double monthlyEssentials);

        static void assignIncomeBrackets(std::vector<Person>& population);

        static void calculateWages(Person& person);

        static void hire(Person& person, const EmploymentConfig& config, bool partTime, double shock);

        static void layOff(Person& person);
};
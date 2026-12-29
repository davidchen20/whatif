#pragma once

#include "agents/Person.hpp"
#include "config/EmploymentConfig.hpp"
#include <stdexcept>
#include <cmath>
#include <random>

class EmploymentSystem {
    public:
        static void updateEmployment(Person& person, const EmploymentConfig& config, std::mt19937& rng);

        static void calculateWages(Person& person);

        static void hire(Person& person, const EmploymentConfig& config, bool partTime, double shock);

        static void layOff(Person& person);
};
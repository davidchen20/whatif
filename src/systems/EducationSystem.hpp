#pragma once

#include "config/EducationConfig.hpp"
#include "simulation/KeyedRandom.hpp"

class EducationSystem {
public:
    static void initializeStudent(Person& person);
    static double tuition(const Person& person, const EducationConfig& config);
    static void finishMonth(Person& person, const EducationConfig& config, const KeyedRandom& rng);
};

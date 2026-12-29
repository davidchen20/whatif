#pragma once

#include "config/EducationConfig.hpp"
#include <random>

class EducationSystem {
public:
    static void initializeStudent(Person& person);
    static double tuition(const Person& person, const EducationConfig& config);
    static void finishMonth(Person& person, const EducationConfig& config, std::mt19937& rng);
};

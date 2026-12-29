#pragma once

#include "agents/Person.hpp"
#include "config/PopulationConfig.hpp"
#include "config/EmploymentConfig.hpp"
#include "systems/EmploymentSystem.hpp"
#include <vector>

class PopulationGenerator {
    friend class HouseholdGenerator;
    struct Profile {
        int age;
        int reference = -1;
        double educationMatch = 0;
        double wageCorrelation = 0;
        bool drawBalances = true;
    };
    static std::vector<Person> generateProfiles(int size, unsigned seed, const PopulationConfig&,
                                                const EmploymentConfig&, const std::vector<Profile>&);
public:
    static std::vector<Person> generate(int size, unsigned int seed, const PopulationConfig& populationConfig = {}, const EmploymentConfig& employmentConfig = {});
};

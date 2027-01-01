#pragma once

#include "config/ScenarioConfig.hpp"

struct HouseholdPopulation {
    std::vector<Person> people;
    std::vector<Household> households;
    std::vector<Relationship> relationships;
};

class HouseholdGenerator {
public:
    static void validateSize(int size, const ScenarioConfig& config);
    static HouseholdPopulation generate(int size, unsigned seed, const ScenarioConfig& config = {});
};

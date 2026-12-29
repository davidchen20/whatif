#pragma once

#include "Statistics.hpp"
#include "agents/Government.hpp"
#include "agents/Person.hpp"
#include "agents/Household.hpp"
#include "systems/Consumption.hpp"
#include <vector>

class StatisticsSystem {
public:
    static MonthlyStatistics collect(const std::vector<Person>& population,
                                     const Government& government,
                                     const MonthlyFlows& flows, int month,
                                     const std::vector<Household>& homes = {});
};

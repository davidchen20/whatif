#pragma once

#include "agents/Person.hpp"
#include "agents/Government.hpp"
#include "config/PolicyConfig.hpp"

class FiscalSystem {
    public:
        // calculate an individual's taxes and benefits
        static void apply(Person& person, Government& government, const PolicyConfig& policy);
        
        // update government finances based on total revenue and expenditure
        static void settleBudget(Government& government);
};
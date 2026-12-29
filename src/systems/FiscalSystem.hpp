#pragma once

#include "agents/Person.hpp"
#include "agents/Government.hpp"
#include "config/PolicyConfig.hpp"

// Government Finances
class FiscalSystem {
    public:
        // does a bunch of initialization
        static void beginMonth(Government& government);

        // calculate an individual's taxes and benefits
        static void applyPolicies(Person& person, Government& government, const PolicyConfig& policy);
        
        // update government finances based on total revenue and expenditure
        static void settleBudget(Government& government);
};
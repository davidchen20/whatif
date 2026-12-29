#pragma once

#include "agents/Person.hpp"
#include "agents/Relationship.hpp"
#include <span>
#include "agents/Government.hpp"
#include "config/PolicyConfig.hpp"

// Government Finances
class FiscalSystem {
    public:
        // does a bunch of initialization
        static void beginMonth(Government& government);

        // calculate an individual's taxes and benefits
        static void applyPolicies(Person& person, Government& government, const PolicyConfig& policy);
        
        static void applyPolicies(std::span<Person> people, std::span<const Relationship> links,
                                  Government& government, const PolicyConfig& policy, int monthOfYear);

        // update government finances based on total revenue and expenditure
        static void settleBudget(Government& government);
};
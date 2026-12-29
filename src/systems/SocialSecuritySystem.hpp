#pragma once

#include "agents/Person.hpp"
#include "config/EmploymentConfig.hpp"
#include "config/PayrollConfig.hpp"
#include <span>

class SocialSecuritySystem {
public:
    static void initialize(std::span<Person> people, const PayrollConfig& config,
                           const EmploymentConfig& jobs, unsigned seed);
    static double retirementBenefit(const EarningsRecord& record);
    static void recordMonth(Person& person, const PayrollConfig& config, int month);
};

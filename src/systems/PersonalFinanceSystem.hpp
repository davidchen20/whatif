#pragma once

#include "agents/Person.hpp"

// Personal Finances
class PersonalFinanceSystem {
    public:
        static double repayDebt(Person& person, double surplus);
};
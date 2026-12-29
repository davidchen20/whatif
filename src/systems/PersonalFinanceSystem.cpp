#include "PersonalFinanceSystem.hpp"
#include <algorithm>

double PersonalFinanceSystem::repayDebt(Person& person, double surplus) {
    if (person.debt <= 0 || surplus <= 0) return 0.;

    double rate = std::clamp(person.behavioralCharacteristics.propensityToRepayDebt, 0., 1.);

    double payment = std::min(person.debt, surplus * rate);

    person.debt -= payment;

    return payment;
}
#pragma once

#include "config/HealthcareConfig.hpp"
#include "systems/Consumption.hpp"

class HealthcareSystem {
public:
    // Price coverage for the patient before any household bill sharing.
    static void apply(Person& patient, const HealthcareConfig& policy, MonthlyFlows& flows);
};

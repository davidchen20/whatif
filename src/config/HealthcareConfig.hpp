#pragma once

#include <stdexcept>

enum class HealthcareModel { Off, Medicare, Universal };

struct HealthcareConfig {
    HealthcareModel model = HealthcareModel::Off;
    int eligibilityAge = 65;
    double publicShare = .80;
    double wageTaxRate = 0; // Optional employee levy in addition to existing payroll taxes.

    void validate() const {
        if (model < HealthcareModel::Off || model > HealthcareModel::Universal)
            throw std::invalid_argument("Unknown healthcare.model");
        if (eligibilityAge < 0 || !(publicShare >= 0 && publicShare <= 1) ||
            !(wageTaxRate >= 0 && wageTaxRate <= 1))
            throw std::invalid_argument("Invalid healthcare policy settings");
    }
};

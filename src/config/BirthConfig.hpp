#pragma once

struct BirthConfig {
    bool enabled = false;
    double annualProbability = .053; // Per eligible household, see docs/births.md.
    void validate() const;
};

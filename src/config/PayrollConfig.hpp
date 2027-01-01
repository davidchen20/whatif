#pragma once

struct PayrollConfig {
    bool enabled = false;
    double socialSecurityRate = .062; // Each side
    double wageBase = 184500;
    double medicareRate = .0145; // Each side
    double additionalMedicareRate = .009;
    double withholdingThreshold = 200000;
    double earningsPerCredit = 1890;
    int claimAge = 67;
    bool estimatePriorEarnings = true;
    double priorWorkProbability = .75; // Synthetic probability per working-age year
    void validate() const;
};

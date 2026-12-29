#include "simulation/Experiment.hpp"

#include <iostream>
#include <string_view>

void runHealthcareComparison() {
    Experiment experiment(10000, 42, 12);
    ScenarioConfig medicare;
    medicare.useHouseholds = true;
    medicare.policy.tax.model = IncomeTaxModel::Federal2026;
    medicare.policy.payroll.enabled = true;
    medicare.policy.healthcare = {HealthcareModel::Medicare, 65, .80, 0};

    auto universal = medicare;
    universal.policy.healthcare = {HealthcareModel::Universal, 0, 1., .03};
    experiment.addScenario("medicare", medicare);
    experiment.addScenario("universal_healthcare", universal);
    experiment.run();
    experiment.exportResults("results");
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--healthcare") {
        runHealthcareComparison();
        return 0;
    }
    if (argc != 1) {
        std::cerr << "Usage: whatif [--healthcare]\n";
        return 1;
    }

    Experiment experiment(10000, 42, 120);

    ScenarioConfig baseline;

    ScenarioConfig ubi = baseline;
    ubi.policy.ubiEnabled = true;
    ubi.policy.monthlyUBI = 1000;

    experiment.addScenario("baseline", baseline);
    experiment.addScenario("ubi", ubi);

    experiment.run();
    experiment.exportResults("results"); 
    
    return 0;
}
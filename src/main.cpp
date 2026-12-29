#include "simulation/Experiment.hpp"

int main() {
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
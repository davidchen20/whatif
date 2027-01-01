#include "simulation/Simulation.hpp"
#include <iostream>

int main() {
    std::cout << "seed,age,opening,survivors\n";
    for (unsigned seed = 1; seed <= 100; ++seed) {
        Simulation constant;
        constant.initializePopulation(240, seed, {}, {}, {}, {}, {}, MortalityConfig{{.02}});
        constant.run(600);
        int survivors = 0;
        for (const auto& p : constant.people()) survivors += p.resident();
        std::cout << seed << ",-1,240," << survivors << '\n';

        PopulationConfig config;
        config.ageWeights.fill(0);
        for (int band : {2, 5, 7}) config.ageWeights[band] = 1;
        Simulation cohort;
        cohort.initializePopulation(900, seed, config, {}, {}, {}, {}, MortalityConfig::ssa2023());
        std::vector<int> ages;
        for (const auto& p : cohort.people()) ages.push_back(p.age);
        cohort.run(120);
        for (int age : {25, 50, 75}) {
            int opening = 0, alive = 0;
            for (const auto& p : cohort.people()) {
                if (ages.at(p.id) != age) continue;
                ++opening;
                alive += p.resident();
            }
            std::cout << seed << ',' << age << ',' << opening << ',' << alive << '\n';
        }
    }
}

#include "simulation/Simulation.hpp"

int main() {
    Simulation sim;

    sim.initializePopulation(10000, 42);
    sim.run(120);

    return 0;
}
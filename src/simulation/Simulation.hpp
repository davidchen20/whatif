#include "agents/Person.hpp"
#include <vector>
#include <random>

class Simulation {
    private:
        std::vector<Person> population;
        int currentMonth = 0;

    public:
        void initializePopulation(int populationSize, unsigned int seed);
        void step();
        void run(int months);
};

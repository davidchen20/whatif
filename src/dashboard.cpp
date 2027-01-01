// Run one scenario in a private working directory supplied by the dashboard.
#include "simulation/Experiment.hpp"
#include "simulation/Simulation.hpp"
#include "statistics/StatisticsCsv.hpp"
#include <fstream>
#include <iostream>
#include <string_view>
#include <limits>
#include <iomanip>
#include <vector>

int main(int argc, char** argv) try {
    const bool bundle = argc == 2 && std::string_view(argv[1]) == "--bundle";
    const bool study = argc == 2 && std::string_view(argv[1]) == "--study";
    if (argc != 1 && !bundle && !study) throw std::invalid_argument("Usage: whatif_dashboard [--bundle|--study]");
    int population, months, track;
    long long seed;
    PolicyConfig policy;
    EmploymentConfig jobs;
    if (!(std::cin >> population >> months >> seed >> track >> policy.incomeTaxRate
          >> policy.monthlyUBI >> policy.monthlyUnemploymentBenefit
          >> jobs.monthlyJobLossProbability >> jobs.retirementSavingsYears)
        || population < 1 || months < 1 || track < 0 || track >= population
        || seed < 0 || seed > std::numeric_limits<unsigned>::max())
        throw std::invalid_argument("Invalid dashboard run settings");

    policy.ubiEnabled = policy.monthlyUBI > 0;
    // Older dashboard requests can omit trailing options.
    auto hasOption = [] { return !std::cin.eof() && (std::cin >> std::ws).peek() != EOF; };
    bool households = false, progressive = false;
    if (hasOption() && !(std::cin >> households))
        throw std::invalid_argument("Invalid household mode");
    if (hasOption() && !(std::cin >> progressive))
        throw std::invalid_argument("Invalid tax model");
    if (progressive) policy.tax.model = IncomeTaxModel::Federal2026;
    if (hasOption() && !(std::cin >> policy.payroll.enabled))
        throw std::invalid_argument("Invalid payroll mode");
    if (hasOption()) {
        int coverage;
        auto& care = policy.healthcare;
        if (!(std::cin >> coverage >> care.eligibilityAge >> care.publicShare >> care.wageTaxRate)
            || coverage < 0 || coverage > 2)
            throw std::invalid_argument("Invalid healthcare settings");
        care.model = static_cast<HealthcareModel>(coverage);
    }
    bool mortality = false;
    if (hasOption() && !(std::cin >> mortality)) throw std::invalid_argument("Invalid mortality setting");
    ScenarioConfig config;
    if (hasOption() && !(std::cin >> config.births.enabled >> config.births.annualProbability))
        throw std::invalid_argument("Invalid birth settings");
    if (hasOption() && !(std::cin >> config.childcare))
        throw std::invalid_argument("Invalid childcare setting");
    auto& moves = config.households.independentLiving;
    if (hasOption() && !(std::cin >> moves.enabled >> moves.moveOutProbability
                        >> moves.studentMultiplier >> moves.returnProbability))
        throw std::invalid_argument("Invalid independent living settings");
    if (hasOption() && !(std::cin >> config.migration.monthlyArrivals >> config.migration.monthlyEmigrationProbability))
        throw std::invalid_argument("Invalid migration settings");
    if (hasOption()) throw std::invalid_argument("Unexpected dashboard settings");
    Experiment experiment(population, seed, months, track);
    if (mortality) config.mortality = MortalityConfig::ssa2023();
    config.policy = policy;
    config.employment = jobs;
    config.useHouseholds = households;
    experiment.addScenario("statistics", config);
    struct OpeningPerson {
        int age;
        EmploymentStatus status;
    };
    std::vector<OpeningPerson> opening;
    std::vector<std::pair<bool, double>> closing;
    int observation = 0;
    experiment.run([&](const std::string&, const Simulation& sim) {
        if (observation == 0) {
            for (const auto& p : sim.people()) opening.push_back({p.age, p.employmentStatus});
        }
        if (observation == months) {
            for (int i = 0; i < population; ++i) {
                const auto& p = sim.people().at(i);
                closing.emplace_back(p.resident(), p.netWorth());
            }
        }
        ++observation;
    });
    if (bundle) {
        std::ofstream snapshot("population_snapshot.csv");
        snapshot.exceptions(std::ios::badbit | std::ios::failbit);
        snapshot << "id,opening_age,opening_status,resident,net_worth\n" << std::setprecision(17);
        for (int i = 0; i < population; ++i) {
            snapshot << i << ',' << opening.at(i).age << ','
                     << static_cast<int>(opening.at(i).status) << ','
                     << closing.at(i).first << ',' << closing.at(i).second << '\n';
        }
    }
    if (bundle) {
        experiment.exportBundle("bundle");
    } else {
        writeStatisticsCsv("statistics.csv", experiment.results("statistics"), study);
        std::ofstream person;
        person.exceptions(std::ios::badbit | std::ios::failbit);
        person.open("person.csv");
        person << experiment.personCsv("statistics");
        person.close();
    }
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

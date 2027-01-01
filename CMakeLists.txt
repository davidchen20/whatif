cmake_minimum_required(VERSION 3.16)

project(whatif LANGUAGES CXX)

add_library(whatif_core
    src/config/ScenarioConfig.cpp
    src/simulation/Simulation.cpp
    src/simulation/Experiment.cpp
    src/statistics/StatisticsCsv.cpp
    src/statistics/StatisticsSystem.cpp
    src/generators/PopulationGenerator.cpp
    src/generators/HouseholdGenerator.cpp
    src/systems/HealthcareSystem.cpp
    src/systems/HouseholdSystem.cpp
    src/systems/Consumption.cpp
    src/systems/PersonalFinanceSystem.cpp
    src/systems/FiscalSystem.cpp
    src/systems/TaxSystem.cpp
    src/systems/SocialSecuritySystem.cpp
    src/systems/FinancialShockSystem.cpp
    src/systems/EmploymentSystem.cpp
    src/systems/EducationSystem.cpp
)
target_compile_features(whatif_core PUBLIC cxx_std_20)
target_include_directories(whatif_core PUBLIC src)

add_executable(whatif src/main.cpp)
target_link_libraries(whatif PRIVATE whatif_core)
add_executable(whatif_dashboard src/dashboard.cpp)
target_link_libraries(whatif_dashboard PRIVATE whatif_core)

include(CTest)
if(BUILD_TESTING)
    foreach(test_name validation keyed_random accounting healthcare payroll tax household_system households household_config population consumption employment education shocks statistics experiment)
        add_executable(${test_name}_tests tests/${test_name}.cpp)
        target_link_libraries(${test_name}_tests PRIVATE whatif_core)
        add_test(NAME ${test_name} COMMAND ${test_name}_tests)
    endforeach()
endif()

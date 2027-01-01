cmake_minimum_required(VERSION 3.16)

project(whatif LANGUAGES CXX)

add_custom_target(whatif_build_info
    COMMAND ${CMAKE_COMMAND}
        "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/BuildInfo.hpp"
        "-DCOMPILER=${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
        "-DPLATFORM=${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR}"
        -P cmake/BuildInfo.cmake
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/BuildInfo.hpp"
    VERBATIM)

add_library(whatif_core
    src/simulation/Artifacts.cpp
    src/config/ScenarioConfig.cpp
    src/simulation/Simulation.cpp
    src/simulation/Experiment.cpp
    src/statistics/StatisticsCsv.cpp
    src/statistics/StatisticsSystem.cpp
    src/generators/PopulationGenerator.cpp
    src/generators/HouseholdGenerator.cpp
    src/systems/HealthcareSystem.cpp
    src/systems/HouseholdSystem.cpp
    src/systems/PartnershipSystem.cpp
    src/systems/IndependentLiving.cpp
    src/systems/BirthSystem.cpp
    src/systems/MortalitySystem.cpp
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
add_dependencies(whatif_core whatif_build_info)
target_include_directories(whatif_core PUBLIC src PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(whatif_core SYSTEM PRIVATE third_party)

add_executable(whatif_affordability src/affordability.cpp)
target_link_libraries(whatif_affordability PRIVATE whatif_core)
add_executable(whatif src/main.cpp)
target_link_libraries(whatif PRIVATE whatif_core)
add_executable(whatif_dashboard src/dashboard.cpp)
target_link_libraries(whatif_dashboard PRIVATE whatif_core)

include(CTest)
if(BUILD_TESTING)
    foreach(test_name demographic_validation partnerships marriage independent_living childcare births child_age mortality validation keyed_random accounting healthcare payroll tax household_system households household_config population consumption employment education shocks statistics experiment)
        add_executable(${test_name}_tests tests/${test_name}.cpp)
        target_link_libraries(${test_name}_tests PRIVATE whatif_core)
        add_test(NAME ${test_name} COMMAND ${test_name}_tests)
    endforeach()
endif()

add_executable(survival_cohorts EXCLUDE_FROM_ALL analysis/survival_cohorts.cpp)
target_link_libraries(survival_cohorts PRIVATE whatif_core)

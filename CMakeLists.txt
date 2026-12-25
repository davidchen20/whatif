cmake_minimum_required(VERSION 3.16)

project(whatif LANGUAGES CXX)

add_executable(whatif
    src/main.cpp
    src/simulation/Simulation.cpp
    src/generators/PopulationGenerator.cpp
)

target_compile_features(whatif PRIVATE cxx_std_20)
target_include_directories(whatif PRIVATE src)

include(CTest)
if(BUILD_TESTING)
    add_executable(population_tests tests/population.cpp src/generators/PopulationGenerator.cpp)
    target_compile_features(population_tests PRIVATE cxx_std_20)
    target_include_directories(population_tests PRIVATE src)
    add_test(NAME population COMMAND population_tests)
endif()

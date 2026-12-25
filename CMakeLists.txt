cmake_minimum_required(VERSION 3.16)

project(whatif LANGUAGES CXX)

add_executable(whatif
    src/main.cpp
    src/simulation/Simulation.cpp
)

target_compile_features(whatif PRIVATE cxx_std_20)
target_include_directories(whatif PRIVATE src)

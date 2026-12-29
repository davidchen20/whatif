#pragma once

#include "agents/Person.hpp"
#include <map>
#include <vector>

struct EducationProgram {
    int months;
    double monthlyDropoutProbability;
    double monthlyTuition;
};

struct EducationPath {
    EducationLevel program;
    double probability;
};

struct EducationConfig {
    // Synthetic scenarios. Unallocated probability means leaving school with the award.
    std::map<EducationLevel, EducationProgram> programs = {
        {EducationLevel::HighSchool,   {48, 0.002, 0}},
        {EducationLevel::Vocational,   {18, 0.010, 300}},
        {EducationLevel::Associate,    {24, 0.010, 350}},
        {EducationLevel::Bachelor,     {48, 0.007, 800}},
        {EducationLevel::Master,       {24, 0.005, 1000}},
        {EducationLevel::Doctorate,    {60, 0.005, 500}},
        {EducationLevel::Professional, {36, 0.005, 1800}}
    };
    std::map<EducationLevel, std::vector<EducationPath>> pathways = {
        {EducationLevel::HighSchool, {{EducationLevel::Vocational, 0.1},
                                      {EducationLevel::Associate, 0.2},
                                      {EducationLevel::Bachelor, 0.35}}},
        {EducationLevel::Bachelor, {{EducationLevel::Master, 0.2},
                                    {EducationLevel::Professional, 0.05}}},
        {EducationLevel::Master, {{EducationLevel::Doctorate, 0.1}}}
    };
    void validate() const;
};

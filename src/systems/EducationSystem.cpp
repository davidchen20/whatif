#include "EducationSystem.hpp"
#include <cmath>
#include <stdexcept>

namespace {
using E = EducationLevel;

void enroll(Person& p, E program, int elapsed = 0) {
    p.isStudent = program != E::None;
    p.pursuingEducation = program;
    p.monthsInProgram = elapsed;
}

void graduate(Person& p, const EducationConfig& config, const KeyedRandom& rng) {
    p.education = p.pursuingEducation;
    enroll(p, E::None);
    const auto paths = config.pathways.find(p.education);
    if (paths == config.pathways.end()) return;
    double draw = rng.uniform(p.id, RandomEvent::Pathway);
    for (const auto& path : paths->second) {
        draw -= path.probability;
        if (draw < 0) {
            enroll(p, path.program);
            return;
        }
    }
}
}

void EducationConfig::validate() const {
    if (!programs.contains(E::HighSchool))
        throw std::invalid_argument("Missing high school program");
    for (const auto& [level, program] : programs) {
        if (level < E::HighSchool || level > E::Professional || program.months <= 0 ||
            !(program.monthlyDropoutProbability >= 0 && program.monthlyDropoutProbability <= 1) ||
            !std::isfinite(program.monthlyTuition) || program.monthlyTuition < 0)
            throw std::invalid_argument("Invalid education program");
    }
    for (const auto& [source, paths] : pathways) {
        if (!programs.contains(source)) throw std::invalid_argument("Unknown graduation program");
        double total = 0;
        for (const auto& path : paths) {
            if (!programs.contains(path.program) || path.program <= source ||
                !(path.probability >= 0 && path.probability <= 1))
                throw std::invalid_argument("Invalid education pathway");
            total += path.probability;
        }
        if (total > 1 + 1e-12) throw std::invalid_argument("Education probabilities exceed one");
    }
}

void EducationSystem::initializeStudent(Person& p) {
    if (p.age < 5 || p.age >= 18) return;
    if (p.age < 11) {
        enroll(p, E::Primary, (p.age - 5) * 12);
    } else {
        p.education = p.age < 14 ? E::Primary : E::SomeHighSchool;
        // Ages 11-13 attend middle school before starting the diploma program.
        if (p.age < 14) enroll(p, E::SomeHighSchool, (p.age - 11) * 12);
        else enroll(p, E::HighSchool, (p.age - 14) * 12);
    }
}

double EducationSystem::tuition(const Person& p, const EducationConfig& config) {
    if (!p.isStudent || p.pursuingEducation < E::HighSchool) return 0;
    return config.programs.at(p.pursuingEducation).monthlyTuition;
}

void EducationSystem::finishMonth(Person& p, const EducationConfig& config, const KeyedRandom& rng) {
    if (!p.isStudent || p.pursuingEducation == E::None) return;
    ++p.monthsInProgram;
    if (p.pursuingEducation == E::Primary || p.pursuingEducation == E::SomeHighSchool) {
        const bool primary = p.pursuingEducation == E::Primary;
        if (p.monthsInProgram >= (primary ? 72 : 36)) {
            p.education = p.pursuingEducation;
            enroll(p, primary ? E::SomeHighSchool : E::HighSchool);
        }
        return;
    }
    const auto& program = config.programs.at(p.pursuingEducation);
    if (rng.uniform(p.id, RandomEvent::Dropout) < program.monthlyDropoutProbability)
        enroll(p, E::None);
    else if (p.monthsInProgram >= program.months)
        graduate(p, config, rng);
}

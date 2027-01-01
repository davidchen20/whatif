#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

// Stable identifiers for paired experiments. Never renumber existing events.
enum class RandomEvent : std::uint32_t {
    Medical = 1, MedicalCost = 2, Repair = 3, RepairCost = 4, Other = 5, OtherCost = 6,
    StartSearch = 10, StopSearch = 11, Quit = 12, JobLoss = 13, JobOffer = 14,
    PartTime = 15, Wage = 16, LaborEntry = 17, Retirement = 18, Dropout = 20, Pathway = 21, Support = 30,
    CareerWage = 40, PriorWork = 41, PriorPartTime = 42, Mortality = 50, Birth = 51, MoveOut = 52, ReturnHome = 53, Marriage = 54, Match = 55, MatchOrder = 56, Dissolve = 57, FamilyBill = 58, Emigrate = 59, ArrivalSeed = 60
};

class KeyedRandom {
    using Word = std::uint32_t;
    using Block = std::array<Word, 4>;
    Word seed, month;

    // Philox4x32-10. Each round multiplies two lanes and permutes the halves.
    static constexpr Block philox(Block c, Word k0, Word k1) {
        for (int round = 0; round < 10; ++round) {
            const std::uint64_t a = 0xD2511F53ULL * c[0];
            const std::uint64_t b = 0xCD9E8D57ULL * c[2];
            c = {Word(b >> 32) ^ c[1] ^ k0, Word(b), Word(a >> 32) ^ c[3] ^ k1, Word(a)};
            k0 += 0x9E3779B9u;
            k1 += 0xBB67AE85u;
        }
        return c;
    }

    constexpr Block draw(Word id, RandomEvent event, Word index) const {
        return philox({id, month, index, 0}, seed, static_cast<Word>(event));
    }

    static constexpr double unit(Word hi, Word lo) {
        return (std::uint64_t(hi) << 21 | (lo >> 11)) * 0x1p-53;
    }

public:
    constexpr KeyedRandom(Word seed, Word month) : seed(seed), month(month) {}

    constexpr double uniform(Word id, RandomEvent event, Word index = 0) const {
        const auto c = draw(id, event, index);
        return unit(c[0], c[1]);
    }

    double normal(Word id, RandomEvent event, Word index = 0) const {
        const auto c = draw(id, event, index);
        // Box-Muller with radial input in (0, 1]. No cached spare across events.
        return std::sqrt(-2 * std::log(1 - unit(c[0], c[1]))) *
               std::cos(2 * std::numbers::pi * unit(c[2], c[3]));
    }
};

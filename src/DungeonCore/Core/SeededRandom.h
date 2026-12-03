#pragma once

#include "Core/RandomSource.h"

#include <cstdint>
#include <random>

namespace dungeon {

// Deterministic RandomSource: the same seed always produces the same sequence.
class SeededRandom final : public RandomSource {
public:
    explicit SeededRandom(std::uint64_t seed);

    int uniformInt(int min, int max) override;
    std::optional<std::uint64_t> seed() const override { return seed_; }

private:
    std::uint64_t seed_;
    std::mt19937_64 engine_;
};

} // namespace dungeon

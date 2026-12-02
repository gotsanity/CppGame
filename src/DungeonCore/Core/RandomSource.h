#pragma once

namespace dungeon {

// The single injection point for randomness. Everything random in the game (dice, generators,
// wander timers) draws from the RandomSource handed to Game, so a seed fixes the whole run.
// Tests that need specific rolls can supply a scripted implementation.
class RandomSource {
public:
    virtual ~RandomSource() = default;

    // Uniform integer in the closed range [min, max]. Requires min <= max.
    virtual int uniformInt(int min, int max) = 0;

protected:
    RandomSource() = default;
    RandomSource(const RandomSource&) = default;
    RandomSource& operator=(const RandomSource&) = default;
};

} // namespace dungeon

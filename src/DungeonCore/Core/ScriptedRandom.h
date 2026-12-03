#pragma once

#include "Core/RandomSource.h"
#include "Core/SeededRandom.h"

#include <cstddef>
#include <cstdint>
#include <deque>

namespace dungeon {

// A RandomSource that answers chosen draws with forced values, for tests that need a specific
// roll (a natural 20, a natural 1, a roll equal to the target's AC). It goes through the same
// injection point as SeededRandom: hand it to Game's constructor.
//
// Forced values are keyed by range: forceD20(20) answers the next uniformInt(1, 20) call, i.e.
// the next d20, whatever other draws (run seed, wander timers, directions) happen in between.
// Values for the same range are used in the order they were forced. Any draw with no forced
// value waiting for its range comes from a SeededRandom, so the rest of the game stays
// deterministic.
class ScriptedRandom final : public RandomSource {
public:
    explicit ScriptedRandom(std::uint64_t fallbackSeed = 42)
        : fallback_{fallbackSeed}
    {
    }

    // The next uniformInt(min, max) returns `value` (which must lie in [min, max]).
    void force(int min, int max, int value);
    // The next roll of a die with `sides` sides (uniformInt(1, sides)) comes up `value`.
    void forceDie(int sides, int value) { force(1, sides, value); }
    void forceD20(int value) { forceDie(20, value); }

    // How many forced values have not been used yet (tests check this is 0 at the end).
    std::size_t pending() const { return forced_.size(); }

    int uniformInt(int min, int max) override;

private:
    struct Forced {
        int min;
        int max;
        int value;
    };

    std::deque<Forced> forced_;
    SeededRandom fallback_;
};

} // namespace dungeon

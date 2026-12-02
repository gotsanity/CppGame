#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace dungeon {

// One finished run, as the graveyard file keeps it.
struct RunRecord {
    int deepestFloor = 1;
    int level = 1;
    std::string className; // e.g. "Fighter" (empty for the placeholder character)
    std::string raceName;  // e.g. "Dwarf"
    std::string killer;    // what killed the player, e.g. "goblin"
    int gold = 0;
    // The seed the run was started from: entering it starts a run on the same floors. Empty when
    // the run's random source had no seed to report.
    std::optional<std::uint64_t> seed;

    friend bool operator==(const RunRecord&, const RunRecord&) = default;
};

} // namespace dungeon

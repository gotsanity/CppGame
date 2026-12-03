#pragma once

#include "Console/ScreenBuffer.h"
#include "Game/CharacterCreation.h"
#include "Graveyard/RunRecord.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dungeon::view {

// The title screen. `seedEntry` is the seed typed so far while the player is entering one
// (nullopt: the plain title menu).
void drawTitle(console::ScreenBuffer& frame, const std::optional<std::string>& seedEntry);

// The graveyard / high-score view: `ranked` runs best first (Graveyard/Graveyard.h's
// rankHighScores), each with its seed, plus any notes about lines of the file that were skipped.
void drawGraveyard(console::ScreenBuffer& frame, const std::vector<RunRecord>& ranked,
    const std::vector<std::string>& notes);

// The character-creation screen: the six rolls with every die (the dropped one dimmed), the
// classes and races to pick from, and the resulting level-1 numbers. `seed` is the run's seed.
void drawCharacterCreation(console::ScreenBuffer& frame, const CreationView& creation, std::uint64_t seed,
    const std::vector<std::string>& messages);

} // namespace dungeon::view

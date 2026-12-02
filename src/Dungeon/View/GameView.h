#pragma once

#include "Console/ScreenBuffer.h"
#include "Game/Snapshot.h"

#include <string>
#include <vector>

namespace dungeon::view {

// Draws one frame of the game from the facade's snapshot and message log.
// No game rules here: it only reads what the facade exposes.
void drawGame(console::ScreenBuffer& frame, const Snapshot& snapshot, const std::vector<std::string>& messages);

} // namespace dungeon::view

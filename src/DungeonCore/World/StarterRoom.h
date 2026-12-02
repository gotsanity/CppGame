#pragma once

#include "World/Floor.h"

namespace dungeon {

// The single hard-coded walled room used by the walking skeleton until a FloorGenerator exists.
Floor makeStarterRoom();

} // namespace dungeon

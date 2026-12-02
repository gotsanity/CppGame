#pragma once

#include "World/Floor.h"

namespace dungeon {

// The single hard-coded walled room used until a FloorGenerator exists. It is deliberately
// larger than the map view (160x60) so the scrolling viewport has something to scroll over.
Floor makeStarterRoom();

} // namespace dungeon

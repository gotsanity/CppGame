#pragma once

#include "World/Position.h"

#include <vector>

namespace dungeon {

// What kind of area a region is. Reveal treats them differently: a Room is revealed whole on
// entry, a Cave is revealed by radius like a corridor.
enum class RegionKind {
    Room,
    Cave,
};

// A named area of a floor: a room or a cave pocket. Corridors belong to no region.
// Reveal, stairs placement and special rooms (e.g. the merchant) are chosen from regions.
struct Region {
    int id = 0;                    // index into Floor::regions()
    RegionKind kind = RegionKind::Room;
    std::vector<Position> tiles;   // the walkable squares inside the region (not its walls)

    friend bool operator==(const Region&, const Region&) = default;
};

} // namespace dungeon

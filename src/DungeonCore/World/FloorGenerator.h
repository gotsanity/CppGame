#pragma once

#include "World/Floor.h"
#include "World/FloorSettings.h"
#include "World/Position.h"

#include <cstdint>

namespace dungeon {

// What a generator returns: the floor (tiles + regions), where the player starts, and the one
// down-stair (also present on the floor as Tile::DownStair).
struct GeneratedFloor {
    Floor floor;
    Position start;
    Position downStair;

    friend bool operator==(const GeneratedFloor&, const GeneratedFloor&) = default;
};

// Builds one floor. Every implementation guarantees, for every seed, depth >= 1 and the default
// settings:
//   - every walkable square is reachable from `start` by orthogonal steps;
//   - exactly one Tile::DownStair, at `downStair`, inside the region farthest from `start` by
//     path distance (a region's distance is that of its nearest square);
//   - the same seed, depth and settings always give an identical GeneratedFloor.
// Room-based generators also guarantee at least one loop (a block of wall encircled by walkable
// squares). The shared test suite in tests/DungeonTests/World/FloorGeneratorGuaranteeTests.cpp
// checks all of this; a new generator joins it by adding one line there.
class FloorGenerator {
public:
    virtual ~FloorGenerator() = default;

    virtual GeneratedFloor generate(std::uint64_t seed, int depth, const FloorSettings& settings) const = 0;

protected:
    FloorGenerator() = default;
    FloorGenerator(const FloorGenerator&) = default;
    FloorGenerator& operator=(const FloorGenerator&) = default;
};

} // namespace dungeon

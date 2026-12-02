#pragma once

#include "World/Floor.h"
#include "World/Position.h"

#include <cstdint>

namespace dungeon {

// Tuning for floor generation. Every generator reads the shared fields; generator-specific
// fields live in their own sub-struct. These defaults stand in until the JSON config (ticket 04)
// supplies the values.
struct FloorSettings {
    int width = 80;
    int height = 30;

    // Extra corridors added after the spanning tree, as a percentage of the possible links
    // between neighbouring rooms. Used by the room-based generators (MST, BSP).
    int loopPercent = 20;

    struct Rooms {
        int minSize = 4; // interior width/height, in squares
        int maxSize = 10;
        int maxRooms = 12;
        int placementAttempts = 80;

        friend bool operator==(const Rooms&, const Rooms&) = default;
    } rooms;

    friend bool operator==(const FloorSettings&, const FloorSettings&) = default;
};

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

#pragma once

#include "Core/RandomSource.h"
#include "World/Floor.h"
#include "World/FloorGenerator.h"
#include "World/Position.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace dungeon::rooms {

// Building blocks shared by the room-based generators (room placement + MST, BSP): carving
// rectangular rooms and L-shaped corridors, adding loop corridors, and placing start and stairs.

// A room's interior rectangle (walkable squares only; walls surround it).
struct Rect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    Position centre() const { return {x + width / 2, y + height / 2}; }
};

// A corridor to carve between rooms[a] and rooms[b].
struct Link {
    std::size_t a = 0;
    std::size_t b = 0;
};

bool sameLink(const Link& x, const Link& y);

// Mixes seed and depth into one well-spread engine seed (splitmix64 finaliser).
std::uint64_t mixSeed(std::uint64_t seed, int depth);

// Carves the room and records it as a Room region.
void carveRoom(Floor& floor, const Rect& room);

// An L-shaped one-square corridor between the two rooms' centres; the bend side is random.
void carveCorridor(Floor& floor, const Rect& a, const Rect& b, RandomSource& random);

// Loop corridors after the spanning tree: carves loopPercent of the `candidates` links (rounded,
// at least one) that are not already tree links, in random order, then keeps going only until a
// loop exists. Returns true if the floor now has a loop.
bool addLoopCorridors(Floor& floor, const std::vector<Rect>& rooms, const std::vector<Link>& tree,
                      const std::vector<Link>& candidates, int loopPercent, RandomSource& random);

// Puts the start on a random square of a random room and the one down-stair in the region
// farthest from it.
GeneratedFloor placeStartAndStair(Floor floor, const std::vector<Rect>& rooms, RandomSource& random);

} // namespace dungeon::rooms

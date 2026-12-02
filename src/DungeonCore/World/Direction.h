#pragma once

#include "World/Position.h"

namespace dungeon {

// The eight compass directions a creature can step in.
enum class Direction {
    North,
    NorthEast,
    East,
    SouthEast,
    South,
    SouthWest,
    West,
    NorthWest,
};

// The one-square offset for a step in `direction` (north is y - 1).
constexpr Position offsetOf(Direction direction)
{
    switch (direction) {
    case Direction::North: return {0, -1};
    case Direction::NorthEast: return {1, -1};
    case Direction::East: return {1, 0};
    case Direction::SouthEast: return {1, 1};
    case Direction::South: return {0, 1};
    case Direction::SouthWest: return {-1, 1};
    case Direction::West: return {-1, 0};
    case Direction::NorthWest: return {-1, -1};
    }
    return {0, 0};
}

} // namespace dungeon

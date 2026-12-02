#pragma once

namespace dungeon {

// What occupies one square of a floor.
enum class Tile {
    Wall,
    Floor,
};

constexpr bool isWalkable(Tile tile)
{
    return tile == Tile::Floor;
}

} // namespace dungeon

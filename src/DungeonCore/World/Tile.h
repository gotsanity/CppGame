#pragma once

namespace dungeon {

// What occupies one square of a floor.
enum class Tile {
    Wall,
    Floor,
    DownStair, // the one way down to the next floor; walkable
};

constexpr bool isWalkable(Tile tile)
{
    return tile == Tile::Floor || tile == Tile::DownStair;
}

} // namespace dungeon

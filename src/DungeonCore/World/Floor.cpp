#include "World/Floor.h"

#include <cassert>
#include <cstddef>

namespace dungeon {

namespace {

std::size_t indexOf(Position position, int width)
{
    return static_cast<std::size_t>(position.y) * static_cast<std::size_t>(width) +
           static_cast<std::size_t>(position.x);
}

} // namespace

Floor::Floor(int width, int height, Tile fill)
    : width_{width}
    , height_{height}
    , tiles_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), fill)
{
    assert(width > 0 && height > 0);
}

bool Floor::contains(Position position) const
{
    return position.x >= 0 && position.y >= 0 && position.x < width_ && position.y < height_;
}

Tile Floor::tileAt(Position position) const
{
    return contains(position) ? tiles_[indexOf(position, width_)] : Tile::Wall;
}

bool Floor::isWalkable(Position position) const
{
    return dungeon::isWalkable(tileAt(position));
}

void Floor::setTile(Position position, Tile tile)
{
    assert(contains(position));
    tiles_[indexOf(position, width_)] = tile;
}

} // namespace dungeon

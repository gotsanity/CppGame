#include "World/Floor.h"

#include <cassert>
#include <cstddef>
#include <utility>

namespace dungeon {

namespace {

constexpr int noRegion = -1;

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
    , regionIds_(tiles_.size(), noRegion)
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

const Region* Floor::regionAt(Position position) const
{
    if (!contains(position)) {
        return nullptr;
    }
    const int id = regionIds_[indexOf(position, width_)];
    return id == noRegion ? nullptr : &regions_[static_cast<std::size_t>(id)];
}

int Floor::addRegion(RegionKind kind, std::vector<Position> tiles)
{
    const int id = static_cast<int>(regions_.size());
    for (const Position tile : tiles) {
        assert(contains(tile));
        assert(regionIds_[indexOf(tile, width_)] == noRegion);
        regionIds_[indexOf(tile, width_)] = id;
    }
    regions_.push_back(Region{id, kind, std::move(tiles)});
    return id;
}

} // namespace dungeon

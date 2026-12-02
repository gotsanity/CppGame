#include "World/RevealMap.h"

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

RevealMap::RevealMap(int width, int height)
    : width_{width}
    , height_{height}
    , revealed_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0)
{
    assert(width > 0 && height > 0);
}

bool RevealMap::contains(Position position) const
{
    return position.x >= 0 && position.y >= 0 && position.x < width_ && position.y < height_;
}

bool RevealMap::isRevealed(Position position) const
{
    return contains(position) && revealed_[indexOf(position, width_)] != 0;
}

void RevealMap::reveal(Position position)
{
    if (contains(position)) {
        revealed_[indexOf(position, width_)] = 1;
    }
}

} // namespace dungeon

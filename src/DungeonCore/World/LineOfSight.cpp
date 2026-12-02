#include "World/LineOfSight.h"

#include <algorithm>
#include <cstdlib>

namespace dungeon {

int gridDistance(Position a, Position b)
{
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

bool hasLineOfSight(const Floor& floor, Position from, Position to)
{
    const int dx = std::abs(to.x - from.x);
    const int dy = -std::abs(to.y - from.y);
    const int stepX = from.x < to.x ? 1 : -1;
    const int stepY = from.y < to.y ? 1 : -1;
    int error = dx + dy;
    Position square = from;
    while (square != to) {
        const int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            square.x += stepX;
        }
        if (doubled <= dx) {
            error += dx;
            square.y += stepY;
        }
        if (square != to && floor.tileAt(square) == Tile::Wall) {
            return false;
        }
    }
    return true;
}

} // namespace dungeon

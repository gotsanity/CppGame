#include "World/FloorAnalysis.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <queue>

namespace dungeon {

namespace {

constexpr std::array<Position, 4> orthogonalSteps{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

std::size_t indexOf(const Floor& floor, Position position)
{
    return static_cast<std::size_t>(position.y) * static_cast<std::size_t>(floor.width()) +
           static_cast<std::size_t>(position.x);
}

std::size_t squareCount(const Floor& floor)
{
    return static_cast<std::size_t>(floor.width()) * static_cast<std::size_t>(floor.height());
}

} // namespace

std::vector<int> pathDistances(const Floor& floor, Position start)
{
    std::vector<int> distance(squareCount(floor), unreachableDistance);
    if (!floor.isWalkable(start)) {
        return distance;
    }
    std::queue<Position> frontier;
    distance[indexOf(floor, start)] = 0;
    frontier.push(start);
    while (!frontier.empty()) {
        const Position here = frontier.front();
        frontier.pop();
        const int nextDistance = distance[indexOf(floor, here)] + 1;
        for (const Position step : orthogonalSteps) {
            const Position next = here + step;
            if (floor.isWalkable(next) && distance[indexOf(floor, next)] == unreachableDistance) {
                distance[indexOf(floor, next)] = nextDistance;
                frontier.push(next);
            }
        }
    }
    return distance;
}

const Region& farthestRegion(const Floor& floor, Position start)
{
    const std::vector<int> distance = pathDistances(floor, start);
    const Region* farthest = nullptr;
    int farthestDistance = -1;
    for (const Region& region : floor.regions()) {
        int nearest = unreachableDistance;
        for (const Position tile : region.tiles) {
            nearest = std::min(nearest, distance[indexOf(floor, tile)]);
        }
        if (nearest != unreachableDistance && nearest > farthestDistance) {
            farthest = &region;
            farthestDistance = nearest;
        }
    }
    assert(farthest != nullptr);
    return *farthest;
}

bool hasLoop(const Floor& floor)
{
    // Walls are grouped 8-connected (the dual of orthogonal walking); a wall group that never
    // touches the floor's edge is encircled by walkable squares.
    std::vector<char> seen(squareCount(floor), 0);
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            const Position origin{x, y};
            if (floor.isWalkable(origin) || seen[indexOf(floor, origin)] != 0) {
                continue;
            }
            bool touchesEdge = false;
            std::queue<Position> frontier;
            seen[indexOf(floor, origin)] = 1;
            frontier.push(origin);
            while (!frontier.empty()) {
                const Position here = frontier.front();
                frontier.pop();
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const Position next{here.x + dx, here.y + dy};
                        if (!floor.contains(next)) {
                            touchesEdge = true;
                        }
                        else if (!floor.isWalkable(next) && seen[indexOf(floor, next)] == 0) {
                            seen[indexOf(floor, next)] = 1;
                            frontier.push(next);
                        }
                    }
                }
            }
            if (!touchesEdge) {
                return true;
            }
        }
    }
    return false;
}

} // namespace dungeon

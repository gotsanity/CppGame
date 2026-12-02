#pragma once

// Independent oracles for the floor-generator guarantee tests. Deliberately written separately
// from the generators' own code so the tests cannot pass by sharing a bug with them.

#include "World/Floor.h"
#include "World/Position.h"
#include "World/Tile.h"

#include <array>
#include <cstddef>
#include <limits>
#include <queue>
#include <vector>

namespace dungeon::test {

inline constexpr int unreachable = std::numeric_limits<int>::max();

// Grid of values indexed by Position, sized to a floor.
template <typename T>
class Grid {
public:
    Grid(int width, int height, T fill)
        : width_{width}
        , values_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), fill)
    {
    }

    T& operator[](Position p) { return values_[index(p)]; }
    const T& operator[](Position p) const { return values_[index(p)]; }

private:
    std::size_t index(Position p) const
    {
        return static_cast<std::size_t>(p.y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(p.x);
    }

    int width_;
    std::vector<T> values_;
};

inline constexpr std::array<Position, 4> orthogonalSteps{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

// Orthogonal-step path distance from `start` to every square (unreachable for walls/cut-off squares).
inline Grid<int> pathDistances(const Floor& floor, Position start)
{
    Grid<int> distance{floor.width(), floor.height(), unreachable};
    std::queue<Position> frontier;
    distance[start] = 0;
    frontier.push(start);
    while (!frontier.empty()) {
        const Position here = frontier.front();
        frontier.pop();
        for (const Position step : orthogonalSteps) {
            const Position next = here + step;
            if (floor.isWalkable(next) && distance[next] == unreachable) {
                distance[next] = distance[here] + 1;
                frontier.push(next);
            }
        }
    }
    return distance;
}

// The orthogonal steps of a shortest path from `from` to `to` (empty if unreachable or equal).
inline std::vector<Position> shortestPathSteps(const Floor& floor, Position from, Position to)
{
    // Distances from the goal; walking downhill from `from` follows a shortest path.
    const Grid<int> distance = pathDistances(floor, to);
    std::vector<Position> steps;
    if (distance[from] == unreachable) {
        return steps;
    }
    for (Position here = from; here != to;) {
        for (const Position step : orthogonalSteps) {
            const Position next = here + step;
            if (floor.contains(next) && distance[next] == distance[here] - 1) {
                steps.push_back(step);
                here = next;
                break;
            }
        }
    }
    return steps;
}

inline std::vector<Position> squaresWithTile(const Floor& floor, Tile tile)
{
    std::vector<Position> found;
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            if (floor.tileAt({x, y}) == tile) {
                found.push_back({x, y});
            }
        }
    }
    return found;
}

// The number of wall blocks completely encircled by walkable squares, i.e. the loops the player
// can walk around. Walls are grouped 8-connected (the dual of orthogonal walking); a wall group
// that never touches the floor's edge is enclosed.
inline int countLoops(const Floor& floor)
{
    int loops = 0;
    Grid<char> seen{floor.width(), floor.height(), 0};
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            const Position origin{x, y};
            if (floor.isWalkable(origin) || seen[origin]) {
                continue;
            }
            bool touchesEdge = false;
            std::queue<Position> frontier;
            seen[origin] = 1;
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
                        else if (!floor.isWalkable(next) && !seen[next]) {
                            seen[next] = 1;
                            frontier.push(next);
                        }
                    }
                }
            }
            if (!touchesEdge) {
                ++loops;
            }
        }
    }
    return loops;
}

inline bool hasLoop(const Floor& floor)
{
    return countLoops(floor) > 0;
}

} // namespace dungeon::test

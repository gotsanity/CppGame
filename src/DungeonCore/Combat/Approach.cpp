#include "Combat/Approach.h"

#include "World/LineOfSight.h"

#include <cstddef>
#include <deque>
#include <limits>
#include <vector>

namespace dungeon {

namespace {

constexpr int unreached = std::numeric_limits<int>::max();

constexpr Position neighbourOffsets[] = {
    {0, -1}, {1, 0}, {0, 1}, {-1, 0}, // orthogonal first, so ties prefer straight steps
    {1, -1}, {1, 1}, {-1, 1}, {-1, -1},
};

} // namespace

std::optional<Position> stepToward(
    const Floor& floor, Position from, Position goal, const std::function<bool(Position)>& isBlocked)
{
    if (gridDistance(from, goal) <= 1) {
        return std::nullopt;
    }
    const auto index = [&](Position p) {
        return static_cast<std::size_t>(p.y) * static_cast<std::size_t>(floor.width()) + static_cast<std::size_t>(p.x);
    };
    const auto inside = [&](Position p) { return p.x >= 0 && p.y >= 0 && p.x < floor.width() && p.y < floor.height(); };

    // Breadth-first distances from the goal over squares a walker could stand on (plus `from`).
    std::vector<int> distance(static_cast<std::size_t>(floor.width()) * static_cast<std::size_t>(floor.height()), unreached);
    std::deque<Position> frontier{goal};
    distance[index(goal)] = 0;
    while (!frontier.empty() && distance[index(from)] == unreached) {
        const Position square = frontier.front();
        frontier.pop_front();
        for (const Position offset : neighbourOffsets) {
            const Position next = square + offset;
            if (!inside(next) || distance[index(next)] != unreached || !floor.isWalkable(next)) {
                continue;
            }
            if (next != from && isBlocked(next)) {
                continue;
            }
            distance[index(next)] = distance[index(square)] + 1;
            frontier.push_back(next);
        }
    }

    // Step to the free neighbour closest to the goal: by path if there is one, else as the crow flies.
    std::optional<Position> best;
    int bestPath = distance[index(from)];
    int bestGrid = gridDistance(from, goal);
    for (const Position offset : neighbourOffsets) {
        const Position next = from + offset;
        if (!inside(next) || !floor.isWalkable(next) || next == goal || isBlocked(next)) {
            continue;
        }
        const int path = distance[index(next)];
        const int grid = gridDistance(next, goal);
        const bool closer = path != unreached ? path < bestPath : (bestPath == unreached && grid < bestGrid);
        if (closer) {
            best = next;
            bestPath = path;
            bestGrid = grid;
        }
    }
    return best;
}

} // namespace dungeon

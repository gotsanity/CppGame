#include "World/RoomsAndCorridorsGenerator.h"

#include "Core/SeededRandom.h"
#include "World/RoomLayout.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dungeon {

namespace {

using rooms::Link;
using rooms::Rect;

// True if the rectangles overlap or are closer than `gap` squares apart.
bool tooClose(const Rect& a, const Rect& b, int gap)
{
    return a.x - gap < b.x + b.width && b.x - gap < a.x + a.width && a.y - gap < b.y + b.height &&
           b.y - gap < a.y + a.height;
}

int manhattan(Position a, Position b)
{
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

// Scatters up to maxRooms non-overlapping rooms, keeping at least one wall square between rooms
// and between rooms and the floor's edge.
std::vector<Rect> placeRooms(const FloorSettings& settings, RandomSource& random)
{
    const FloorSettings::Rooms& rules = settings.rooms;
    std::vector<Rect> placed;
    for (int attempt = 0; attempt < rules.placementAttempts && static_cast<int>(placed.size()) < rules.maxRooms;
         ++attempt) {
        Rect room;
        room.width = random.uniformInt(rules.minSize, rules.maxSize);
        room.height = random.uniformInt(rules.minSize, rules.maxSize);
        if (room.width > settings.width - 2 || room.height > settings.height - 2) {
            continue;
        }
        room.x = random.uniformInt(1, settings.width - 1 - room.width);
        room.y = random.uniformInt(1, settings.height - 1 - room.height);
        const bool fits =
            std::none_of(placed.begin(), placed.end(), [&](const Rect& other) { return tooClose(room, other, 1); });
        if (fits) {
            placed.push_back(room);
        }
    }
    return placed;
}

// Prim's algorithm over the complete graph of room centres (Manhattan distance).
std::vector<Link> minimumSpanningTree(const std::vector<Rect>& rooms)
{
    std::vector<Link> tree;
    if (rooms.empty()) {
        return tree;
    }
    std::vector<bool> inTree(rooms.size(), false);
    std::vector<int> bestDistance(rooms.size(), std::numeric_limits<int>::max());
    std::vector<std::size_t> bestFrom(rooms.size(), 0);
    bestDistance[0] = 0;
    for (std::size_t added = 0; added < rooms.size(); ++added) {
        std::size_t next = rooms.size();
        for (std::size_t i = 0; i < rooms.size(); ++i) {
            if (!inTree[i] && (next == rooms.size() || bestDistance[i] < bestDistance[next])) {
                next = i;
            }
        }
        inTree[next] = true;
        if (added > 0) {
            tree.push_back({bestFrom[next], next});
        }
        for (std::size_t i = 0; i < rooms.size(); ++i) {
            const int distance = manhattan(rooms[next].centre(), rooms[i].centre());
            if (!inTree[i] && distance < bestDistance[i]) {
                bestDistance[i] = distance;
                bestFrom[i] = next;
            }
        }
    }
    return tree;
}

// The possible links between neighbouring rooms: each room paired with its few nearest rooms.
std::vector<Link> neighbourLinks(const std::vector<Rect>& rooms)
{
    constexpr std::size_t neighboursPerRoom = 3;
    std::vector<Link> links;
    for (std::size_t i = 0; i < rooms.size(); ++i) {
        std::vector<std::size_t> others;
        for (std::size_t j = 0; j < rooms.size(); ++j) {
            if (j != i) {
                others.push_back(j);
            }
        }
        const auto distanceTo = [&](std::size_t j) { return manhattan(rooms[i].centre(), rooms[j].centre()); };
        std::stable_sort(others.begin(), others.end(),
                         [&](std::size_t p, std::size_t q) { return distanceTo(p) < distanceTo(q); });
        others.resize(std::min(others.size(), neighboursPerRoom));
        for (const std::size_t j : others) {
            const Link link{std::min(i, j), std::max(i, j)};
            if (std::none_of(links.begin(), links.end(), [&](const Link& l) { return rooms::sameLink(l, link); })) {
                links.push_back(link);
            }
        }
    }
    return links;
}

// Rooms joined into one connected, loop-containing layout, or nullopt if this attempt's rooms
// could not make a loop (e.g. too few of them).
std::optional<Floor> tryLayout(const FloorSettings& settings, RandomSource& random, std::vector<Rect>& placed)
{
    placed = placeRooms(settings, random);
    if (placed.size() < 3) {
        return std::nullopt;
    }
    Floor floor{settings.width, settings.height, Tile::Wall};
    for (const Rect& room : placed) {
        rooms::carveRoom(floor, room);
    }
    const std::vector<Link> tree = minimumSpanningTree(placed);
    for (const Link& link : tree) {
        rooms::carveCorridor(floor, placed[link.a], placed[link.b], random);
    }
    if (!rooms::addLoopCorridors(floor, placed, tree, neighbourLinks(placed), settings.loopPercent, random)) {
        return std::nullopt;
    }
    return floor;
}

} // namespace

GeneratedFloor RoomsAndCorridorsGenerator::generate(std::uint64_t seed, int depth, const FloorSettings& settings) const
{
    SeededRandom random{rooms::mixSeed(seed, depth)};

    // A failed attempt draws fresh rooms from the same stream, so the result is still a pure
    // function of seed, depth and settings.
    constexpr int maxAttempts = 50;
    std::vector<Rect> placed;
    std::optional<Floor> layout;
    for (int attempt = 0; attempt < maxAttempts && !layout; ++attempt) {
        layout = tryLayout(settings, random, placed);
    }
    if (!layout) {
        throw std::invalid_argument("RoomsAndCorridorsGenerator: settings leave no room for a looped floor");
    }
    return rooms::placeStartAndStair(std::move(*layout), placed, random);
}

} // namespace dungeon

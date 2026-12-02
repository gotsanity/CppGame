#include "World/RoomsAndCorridorsGenerator.h"

#include "Core/SeededRandom.h"
#include "World/FloorAnalysis.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dungeon {

namespace {

// A room's interior rectangle (walkable squares only; walls surround it).
struct Rect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    Position centre() const { return {x + width / 2, y + height / 2}; }

    // True if the rectangles overlap or are closer than `gap` squares apart.
    bool tooClose(const Rect& other, int gap) const
    {
        return x - gap < other.x + other.width && other.x - gap < x + width && y - gap < other.y + other.height &&
               other.y - gap < y + height;
    }
};

struct Link {
    std::size_t a = 0;
    std::size_t b = 0;
};

int manhattan(Position a, Position b)
{
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

// Scatters up to maxRooms non-overlapping rooms, keeping at least one wall square between rooms
// and between rooms and the floor's edge.
std::vector<Rect> placeRooms(const FloorSettings& settings, RandomSource& random)
{
    const FloorSettings::Rooms& rules = settings.rooms;
    std::vector<Rect> rooms;
    for (int attempt = 0; attempt < rules.placementAttempts && static_cast<int>(rooms.size()) < rules.maxRooms;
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
            std::none_of(rooms.begin(), rooms.end(), [&](const Rect& placed) { return room.tooClose(placed, 1); });
        if (fits) {
            rooms.push_back(room);
        }
    }
    return rooms;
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

void carveRoom(Floor& floor, const Rect& room)
{
    std::vector<Position> tiles;
    for (int y = room.y; y < room.y + room.height; ++y) {
        for (int x = room.x; x < room.x + room.width; ++x) {
            floor.setTile({x, y}, Tile::Floor);
            tiles.push_back({x, y});
        }
    }
    floor.addRegion(RegionKind::Room, std::move(tiles));
}

void carveLine(Floor& floor, Position from, Position to)
{
    const Position step{(to.x > from.x) - (to.x < from.x), (to.y > from.y) - (to.y < from.y)};
    for (Position at = from;; at = at + step) {
        floor.setTile(at, Tile::Floor);
        if (at == to) {
            break;
        }
    }
}

// An L-shaped one-square corridor between the two rooms' centres; the bend side is random.
void carveCorridor(Floor& floor, const Rect& a, const Rect& b, RandomSource& random)
{
    const Position from = a.centre();
    const Position to = b.centre();
    const Position bend = random.uniformInt(0, 1) == 0 ? Position{to.x, from.y} : Position{from.x, to.y};
    carveLine(floor, from, bend);
    carveLine(floor, bend, to);
}

Position randomTileIn(const Rect& room, RandomSource& random)
{
    return {random.uniformInt(room.x, room.x + room.width - 1), random.uniformInt(room.y, room.y + room.height - 1)};
}

// Mixes seed and depth into one well-spread engine seed (splitmix64 finaliser).
std::uint64_t floorSeed(std::uint64_t seed, int depth)
{
    std::uint64_t z = seed + 0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(depth);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

bool sameLink(const Link& x, const Link& y)
{
    return (x.a == y.a && x.b == y.b) || (x.a == y.b && x.b == y.a);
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
            if (std::none_of(links.begin(), links.end(), [&](const Link& l) { return sameLink(l, link); })) {
                links.push_back(link);
            }
        }
    }
    return links;
}

template <typename T>
void shuffle(std::vector<T>& items, RandomSource& random)
{
    for (int i = static_cast<int>(items.size()) - 1; i > 0; --i) {
        std::swap(items[static_cast<std::size_t>(i)], items[static_cast<std::size_t>(random.uniformInt(0, i))]);
    }
}

// Rooms joined into one connected, loop-containing layout, or nullopt if this attempt's rooms
// could not make a loop (e.g. too few of them).
std::optional<Floor> tryLayout(const FloorSettings& settings, RandomSource& random, std::vector<Rect>& rooms)
{
    rooms = placeRooms(settings, random);
    if (rooms.size() < 3) {
        return std::nullopt;
    }
    Floor floor{settings.width, settings.height, Tile::Wall};
    for (const Rect& room : rooms) {
        carveRoom(floor, room);
    }
    const std::vector<Link> tree = minimumSpanningTree(rooms);
    for (const Link& link : tree) {
        carveCorridor(floor, rooms[link.a], rooms[link.b], random);
    }

    // Loop corridors: loopPercent of the neighbour links, at least one, never repeating a tree link.
    const std::vector<Link> neighbours = neighbourLinks(rooms);
    std::vector<Link> extras;
    for (const Link& link : neighbours) {
        if (std::none_of(tree.begin(), tree.end(), [&](const Link& t) { return sameLink(t, link); })) {
            extras.push_back(link);
        }
    }
    shuffle(extras, random);
    const auto wanted = static_cast<std::size_t>(
        std::max(1, (settings.loopPercent * static_cast<int>(neighbours.size()) + 50) / 100));
    std::size_t carved = 0;
    for (const Link& link : extras) {
        // Past the wanted count, keep adding only until a corridor actually closes a loop.
        if (carved >= wanted && hasLoop(floor)) {
            break;
        }
        carveCorridor(floor, rooms[link.a], rooms[link.b], random);
        ++carved;
    }
    if (!hasLoop(floor)) {
        return std::nullopt;
    }
    return floor;
}

} // namespace

GeneratedFloor RoomsAndCorridorsGenerator::generate(std::uint64_t seed, int depth, const FloorSettings& settings) const
{
    SeededRandom random{floorSeed(seed, depth)};

    // A failed attempt draws fresh rooms from the same stream, so the result is still a pure
    // function of seed, depth and settings.
    constexpr int maxAttempts = 50;
    std::vector<Rect> rooms;
    std::optional<Floor> layout;
    for (int attempt = 0; attempt < maxAttempts && !layout; ++attempt) {
        layout = tryLayout(settings, random, rooms);
    }
    if (!layout) {
        throw std::invalid_argument("RoomsAndCorridorsGenerator: settings leave no room for a looped floor");
    }
    Floor floor = std::move(*layout);

    const auto startRoom = static_cast<std::size_t>(random.uniformInt(0, static_cast<int>(rooms.size()) - 1));
    const Position start = randomTileIn(rooms[startRoom], random);

    const Region& stairRegion = farthestRegion(floor, start);
    const Position downStair = stairRegion.tiles[static_cast<std::size_t>(
        random.uniformInt(0, static_cast<int>(stairRegion.tiles.size()) - 1))];
    floor.setTile(downStair, Tile::DownStair);

    return {std::move(floor), start, downStair};
}

} // namespace dungeon

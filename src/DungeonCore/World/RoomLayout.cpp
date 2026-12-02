#include "World/RoomLayout.h"

#include "World/FloorAnalysis.h"

#include <algorithm>
#include <utility>

namespace dungeon::rooms {

namespace {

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

template <typename T>
void shuffle(std::vector<T>& items, RandomSource& random)
{
    for (int i = static_cast<int>(items.size()) - 1; i > 0; --i) {
        std::swap(items[static_cast<std::size_t>(i)], items[static_cast<std::size_t>(random.uniformInt(0, i))]);
    }
}

Position randomTileIn(const Rect& room, RandomSource& random)
{
    return {random.uniformInt(room.x, room.x + room.width - 1), random.uniformInt(room.y, room.y + room.height - 1)};
}

} // namespace

bool sameLink(const Link& x, const Link& y)
{
    return (x.a == y.a && x.b == y.b) || (x.a == y.b && x.b == y.a);
}

std::uint64_t mixSeed(std::uint64_t seed, int depth)
{
    std::uint64_t z = seed + 0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(depth);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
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

void carveCorridor(Floor& floor, const Rect& a, const Rect& b, RandomSource& random)
{
    const Position from = a.centre();
    const Position to = b.centre();
    const Position bend = random.uniformInt(0, 1) == 0 ? Position{to.x, from.y} : Position{from.x, to.y};
    carveLine(floor, from, bend);
    carveLine(floor, bend, to);
}

bool addLoopCorridors(Floor& floor, const std::vector<Rect>& rooms, const std::vector<Link>& tree,
                      const std::vector<Link>& candidates, int loopPercent, RandomSource& random)
{
    std::vector<Link> extras;
    for (const Link& link : candidates) {
        if (std::none_of(tree.begin(), tree.end(), [&](const Link& t) { return sameLink(t, link); })) {
            extras.push_back(link);
        }
    }
    shuffle(extras, random);
    const auto wanted =
        static_cast<std::size_t>(std::max(1, (loopPercent * static_cast<int>(candidates.size()) + 50) / 100));
    std::size_t carved = 0;
    for (const Link& link : extras) {
        // Past the wanted count, keep adding only until a corridor actually closes a loop.
        if (carved >= wanted && hasLoop(floor)) {
            break;
        }
        carveCorridor(floor, rooms[link.a], rooms[link.b], random);
        ++carved;
    }
    return hasLoop(floor);
}

GeneratedFloor placeStartAndStair(Floor floor, const std::vector<Rect>& rooms, RandomSource& random)
{
    const auto startRoom = static_cast<std::size_t>(random.uniformInt(0, static_cast<int>(rooms.size()) - 1));
    const Position start = randomTileIn(rooms[startRoom], random);

    const Region& stairRegion = farthestRegion(floor, start);
    const Position downStair = stairRegion.tiles[static_cast<std::size_t>(
        random.uniformInt(0, static_cast<int>(stairRegion.tiles.size()) - 1))];
    floor.setTile(downStair, Tile::DownStair);

    return {std::move(floor), start, downStair};
}

} // namespace dungeon::rooms

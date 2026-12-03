#include "World/CaveGenerator.h"

#include "Core/SeededRandom.h"
#include "World/FloorAnalysis.h"

#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dungeon {

namespace {

constexpr std::array<Position, 4> orthogonalSteps{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

// Open (walkable) or rock, per square, before the map becomes a Floor.
class CaveMap {
public:
    CaveMap(int width, int height)
        : width_{width}
        , height_{height}
        , open_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0)
    {
    }

    int width() const { return width_; }
    int height() const { return height_; }
    std::size_t size() const { return open_.size(); }

    // Squares that may ever be open: everything but the outer ring, which stays rock.
    bool isInterior(Position p) const { return p.x > 0 && p.y > 0 && p.x < width_ - 1 && p.y < height_ - 1; }

    std::size_t indexOf(Position p) const
    {
        return static_cast<std::size_t>(p.y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(p.x);
    }

    Position positionOf(std::size_t index) const
    {
        const auto w = static_cast<std::size_t>(width_);
        return {static_cast<int>(index % w), static_cast<int>(index / w)};
    }

    // The outer ring is always rock, so for any square on the map this is just a lookup.
    bool isOpen(Position p) const { return p.x >= 0 && p.y >= 0 && p.x < width_ && p.y < height_ && open_[indexOf(p)]; }
    void setOpen(Position p, bool open) { open_[indexOf(p)] = open ? 1 : 0; }

    // Rock squares among the 8 neighbours of interior square `p`.
    int rockAround(Position p) const
    {
        const unsigned char* above = open_.data() + indexOf(p) - static_cast<std::size_t>(width_);
        const unsigned char* row = above + width_;
        const unsigned char* below = row + width_;
        const int open = above[-1] + above[0] + above[1] + row[-1] + row[1] + below[-1] + below[0] + below[1];
        return 8 - open;
    }

private:
    int width_;
    int height_;
    std::vector<unsigned char> open_; // 1 = open; vector<bool> is far slower in Debug builds
};

// Mixes seed and depth into one well-spread engine seed (splitmix64 finaliser). The salt keeps
// cave floors from sharing a random stream with other generators for the same seed and depth.
std::uint64_t floorSeed(std::uint64_t seed, int depth)
{
    constexpr std::uint64_t caveSalt = 0xC0FFEE5EEDC4FEull;
    std::uint64_t z = (seed ^ caveSalt) + 0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(depth);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

CaveMap randomNoise(const FloorSettings& settings, RandomSource& random)
{
    CaveMap map{settings.width, settings.height};
    for (int y = 1; y < map.height() - 1; ++y) {
        for (int x = 1; x < map.width() - 1; ++x) {
            map.setOpen({x, y}, random.uniformInt(1, 100) > settings.caves.fillPercent);
        }
    }
    return map;
}

// One cellular-automata step: a square with 5+ rock neighbours (of 8; off-map counts as rock)
// becomes rock, one with 3 or fewer becomes open, and one with exactly 4 stays as it was.
CaveMap smooth(const CaveMap& map)
{
    CaveMap next = map;
    for (int y = 1; y < map.height() - 1; ++y) {
        for (int x = 1; x < map.width() - 1; ++x) {
            const int rock = map.rockAround({x, y});
            if (rock > 4) {
                next.setOpen({x, y}, false);
            }
            else if (rock < 4) {
                next.setOpen({x, y}, true);
            }
        }
    }
    return next;
}

// The open squares orthogonally connected to `from` (which must be open), restricted to squares
// for which `allowed` holds.
template <typename Allowed>
std::vector<Position> floodFill(const CaveMap& map, Position from, std::vector<bool>& seen, Allowed allowed)
{
    std::vector<Position> pocket{from};
    seen[map.indexOf(from)] = true;
    for (std::size_t i = 0; i < pocket.size(); ++i) {
        for (const Position step : orthogonalSteps) {
            const Position next = pocket[i] + step;
            if (map.isOpen(next) && allowed(next) && !seen[map.indexOf(next)]) {
                seen[map.indexOf(next)] = true;
                pocket.push_back(next);
            }
        }
    }
    return pocket;
}

// Every orthogonally connected pocket of open squares, in row-major order of their first square.
std::vector<std::vector<Position>> pockets(const CaveMap& map)
{
    std::vector<std::vector<Position>> found;
    std::vector<bool> seen(map.size(), false);
    for (std::size_t i = 0; i < map.size(); ++i) {
        const Position square = map.positionOf(i);
        if (map.isOpen(square) && !seen[i]) {
            found.push_back(floodFill(map, square, seen, [](Position) { return true; }));
        }
    }
    return found;
}

// The connectivity pass: the largest pocket is the main cave, and every other pocket is joined to
// the part already connected by the shortest orthogonal tunnel through rock.
void connectPockets(CaveMap& map)
{
    std::vector<std::vector<Position>> all = pockets(map);
    if (all.size() < 2) {
        return;
    }
    std::size_t largest = 0;
    for (std::size_t i = 1; i < all.size(); ++i) {
        if (all[i].size() > all[largest].size()) {
            largest = i;
        }
    }
    std::vector<bool> connected(map.size(), false);
    for (const Position square : all[largest]) {
        connected[map.indexOf(square)] = true;
    }

    // Search state shared by every pocket's search: a square counts as visited in this search when
    // its stamp equals the pocket's number, so nothing needs clearing between searches.
    constexpr std::size_t none = static_cast<std::size_t>(-1);
    std::vector<std::size_t> cameFrom(map.size(), none);
    std::vector<std::size_t> visitedBy(map.size(), none);
    std::vector<Position> frontier;
    for (std::size_t p = 0; p < all.size(); ++p) {
        if (p == largest) {
            continue;
        }
        // Breadth-first search out from this pocket until it touches the connected cave.
        frontier.clear();
        for (const Position square : all[p]) {
            visitedBy[map.indexOf(square)] = p;
            cameFrom[map.indexOf(square)] = none;
            frontier.push_back(square);
        }
        std::optional<Position> reached;
        for (std::size_t head = 0; head < frontier.size() && !reached; ++head) {
            const Position here = frontier[head];
            for (const Position step : orthogonalSteps) {
                const Position next = here + step;
                if (!map.isInterior(next) || visitedBy[map.indexOf(next)] == p) {
                    continue;
                }
                visitedBy[map.indexOf(next)] = p;
                cameFrom[map.indexOf(next)] = map.indexOf(here);
                if (connected[map.indexOf(next)]) {
                    reached = next;
                    break;
                }
                frontier.push_back(next);
            }
        }
        if (!reached) {
            throw std::logic_error("CaveGenerator: a pocket could not reach the main cave");
        }
        // Carve the tunnel back to the pocket, then count the pocket and tunnel as connected.
        for (std::size_t at = cameFrom[map.indexOf(*reached)]; at != none; at = cameFrom[at]) {
            map.setOpen(map.positionOf(at), true);
            connected[at] = true;
        }
        for (const Position square : all[p]) {
            connected[map.indexOf(square)] = true;
        }
    }
}

// Splits the open ground into Cave regions: each connected patch of open squares within one
// regionSize x regionSize sector of the floor is a region.
std::vector<std::vector<Position>> sectorRegions(const CaveMap& map, int regionSize)
{
    std::vector<std::vector<Position>> regions;
    std::vector<bool> seen(map.size(), false);
    for (int top = 0; top < map.height(); top += regionSize) {
        for (int left = 0; left < map.width(); left += regionSize) {
            const auto inSector = [&](Position p) {
                return p.x >= left && p.x < left + regionSize && p.y >= top && p.y < top + regionSize;
            };
            for (int y = top; y < top + regionSize && y < map.height(); ++y) {
                for (int x = left; x < left + regionSize && x < map.width(); ++x) {
                    if (map.isOpen({x, y}) && !seen[map.indexOf({x, y})]) {
                        regions.push_back(floodFill(map, {x, y}, seen, inSector));
                    }
                }
            }
        }
    }
    return regions;
}

// One connected cave floor with at least two regions, or nullopt if this attempt's noise could
// not make one (e.g. the smoothing filled it with rock).
std::optional<Floor> tryCave(const FloorSettings& settings, RandomSource& random)
{
    CaveMap map = randomNoise(settings, random);
    for (int pass = 0; pass < settings.caves.smoothingPasses; ++pass) {
        map = smooth(map);
    }
    connectPockets(map);

    std::vector<std::vector<Position>> regions = sectorRegions(map, settings.caves.regionSize);
    if (regions.size() < 2) {
        return std::nullopt;
    }
    Floor floor{settings.width, settings.height, Tile::Wall};
    for (std::vector<Position>& tiles : regions) {
        for (const Position square : tiles) {
            floor.setTile(square, Tile::Floor);
        }
        floor.addRegion(RegionKind::Cave, std::move(tiles));
    }
    return floor;
}

template <typename T>
const T& pick(const std::vector<T>& items, RandomSource& random)
{
    return items[static_cast<std::size_t>(random.uniformInt(0, static_cast<int>(items.size()) - 1))];
}

} // namespace

GeneratedFloor CaveGenerator::generate(std::uint64_t seed, int depth, const FloorSettings& settings) const
{
    SeededRandom random{floorSeed(seed, depth)};

    // A failed attempt draws fresh noise from the same stream, so the result is still a pure
    // function of seed, depth and settings.
    constexpr int maxAttempts = 50;
    std::optional<Floor> cave;
    for (int attempt = 0; attempt < maxAttempts && !cave; ++attempt) {
        cave = tryCave(settings, random);
    }
    if (!cave) {
        throw std::invalid_argument("CaveGenerator: settings leave no room for a cave with two regions");
    }
    Floor floor = std::move(*cave);

    const Position start = pick(pick(floor.regions(), random).tiles, random);
    const Position downStair = pick(farthestRegion(floor, start).tiles, random);
    floor.setTile(downStair, Tile::DownStair);

    return {std::move(floor), start, downStair};
}

} // namespace dungeon

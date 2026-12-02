#include "World/BspGenerator.h"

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

constexpr std::size_t noChild = std::numeric_limits<std::size_t>::max();

// One node of the partition tree. `area` includes the wall margin around the section's room, so
// rooms in touching sections are always at least two wall squares apart.
struct Section {
    Rect area;
    std::size_t first = noChild; // children, if this section was split
    std::size_t second = noChild;
    std::size_t room = 0;        // index into the rooms, for leaves

    bool isLeaf() const { return first == noChild; }
};

// A section must hold the smallest room plus a wall on each side.
int minimumSectionSide(const FloorSettings& settings)
{
    return settings.rooms.minSize + 2;
}

bool canSplit(int side, const FloorSettings& settings)
{
    return side >= 2 * minimumSectionSide(settings);
}

// Worth splitting: bigger than the biggest room needs, and splittable along some axis.
bool wantsSplit(const Rect& area, const FloorSettings& settings)
{
    const int roomNeeds = settings.rooms.maxSize + 2;
    const bool tooBig = area.width > roomNeeds || area.height > roomNeeds;
    return tooBig && (canSplit(area.width, settings) || canSplit(area.height, settings));
}

void split(std::vector<Section>& sections, std::size_t index, const FloorSettings& settings, RandomSource& random)
{
    const Rect area = sections[index].area;
    const bool canSplitAcross = canSplit(area.width, settings); // a vertical cut, left | right
    const bool canSplitDown = canSplit(area.height, settings);  // a horizontal cut, top / bottom
    bool cutAcross = false;
    if (canSplitAcross && canSplitDown) {
        // Cut the long side of a lopsided section; otherwise either way.
        if (area.width * 4 > area.height * 5) {
            cutAcross = true;
        }
        else if (area.height * 4 > area.width * 5) {
            cutAcross = false;
        }
        else {
            cutAcross = random.uniformInt(0, 1) == 0;
        }
    }
    else {
        cutAcross = canSplitAcross;
    }

    const int minimum = minimumSectionSide(settings);
    Rect a = area;
    Rect b = area;
    if (cutAcross) {
        a.width = random.uniformInt(minimum, area.width - minimum);
        b.x = area.x + a.width;
        b.width = area.width - a.width;
    }
    else {
        a.height = random.uniformInt(minimum, area.height - minimum);
        b.y = area.y + a.height;
        b.height = area.height - a.height;
    }
    sections[index].first = sections.size();
    sections[index].second = sections.size() + 1;
    sections.push_back({a});
    sections.push_back({b});
}

// Splits the largest splittable leaf (ties: earliest) until there are maxRooms leaves or no leaf
// wants splitting. sections[0] is the whole floor.
std::vector<Section> partition(const FloorSettings& settings, RandomSource& random)
{
    std::vector<Section> sections{{Rect{0, 0, settings.width, settings.height}}};
    int leaves = 1;
    while (leaves < settings.rooms.maxRooms) {
        std::optional<std::size_t> largest;
        for (std::size_t i = 0; i < sections.size(); ++i) {
            const Rect& area = sections[i].area;
            if (sections[i].isLeaf() && wantsSplit(area, settings) &&
                (!largest || area.width * area.height >
                                 sections[*largest].area.width * sections[*largest].area.height)) {
                largest = i;
            }
        }
        if (!largest) {
            break;
        }
        split(sections, *largest, settings, random);
        ++leaves;
    }
    return sections;
}

// A room of random size (within the room size limits and the section) at a random spot inside it.
Rect roomIn(const Rect& area, const FloorSettings& settings, RandomSource& random)
{
    Rect room;
    room.width = random.uniformInt(settings.rooms.minSize, std::min(settings.rooms.maxSize, area.width - 2));
    room.height = random.uniformInt(settings.rooms.minSize, std::min(settings.rooms.maxSize, area.height - 2));
    room.x = random.uniformInt(area.x + 1, area.x + area.width - 1 - room.width);
    room.y = random.uniformInt(area.y + 1, area.y + area.height - 1 - room.height);
    return room;
}

int manhattan(Position a, Position b)
{
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

void collectRooms(const std::vector<Section>& sections, std::size_t index, std::vector<std::size_t>& out)
{
    const Section& section = sections[index];
    if (section.isLeaf()) {
        out.push_back(section.room);
        return;
    }
    collectRooms(sections, section.first, out);
    collectRooms(sections, section.second, out);
}

// One link per split, joining the nearest pair of rooms across it: a spanning tree of the rooms.
std::vector<Link> splitLinks(const std::vector<Section>& sections, const std::vector<Rect>& placed)
{
    std::vector<Link> links;
    for (const Section& section : sections) {
        if (section.isLeaf()) {
            continue;
        }
        std::vector<std::size_t> firstRooms;
        std::vector<std::size_t> secondRooms;
        collectRooms(sections, section.first, firstRooms);
        collectRooms(sections, section.second, secondRooms);
        Link best{firstRooms.front(), secondRooms.front()};
        int bestDistance = std::numeric_limits<int>::max();
        for (const std::size_t a : firstRooms) {
            for (const std::size_t b : secondRooms) {
                const int distance = manhattan(placed[a].centre(), placed[b].centre());
                if (distance < bestDistance) {
                    bestDistance = distance;
                    best = {a, b};
                }
            }
        }
        links.push_back(best);
    }
    return links;
}

// True if the two sections share some length of edge.
bool touching(const Rect& a, const Rect& b)
{
    const bool overlapX = a.x < b.x + b.width && b.x < a.x + a.width;
    const bool overlapY = a.y < b.y + b.height && b.y < a.y + a.height;
    const bool besideX = a.x + a.width == b.x || b.x + b.width == a.x;
    const bool besideY = a.y + a.height == b.y || b.y + b.height == a.y;
    return (besideX && overlapY) || (besideY && overlapX);
}

// Candidate loop corridors: every pair of rooms whose sections touch.
std::vector<Link> neighbourLinks(const std::vector<Section>& sections)
{
    std::vector<Link> links;
    for (std::size_t i = 0; i < sections.size(); ++i) {
        for (std::size_t j = i + 1; j < sections.size(); ++j) {
            if (sections[i].isLeaf() && sections[j].isLeaf() && touching(sections[i].area, sections[j].area)) {
                links.push_back({sections[i].room, sections[j].room});
            }
        }
    }
    return links;
}

std::optional<Floor> tryLayout(const FloorSettings& settings, RandomSource& random, std::vector<Rect>& placed)
{
    std::vector<Section> sections = partition(settings, random);
    placed.clear();
    for (Section& section : sections) {
        if (section.isLeaf()) {
            section.room = placed.size();
            placed.push_back(roomIn(section.area, settings, random));
        }
    }
    if (placed.size() < 3) {
        return std::nullopt;
    }
    Floor floor{settings.width, settings.height, Tile::Wall};
    for (const Rect& room : placed) {
        rooms::carveRoom(floor, room);
    }
    const std::vector<Link> tree = splitLinks(sections, placed);
    for (const Link& link : tree) {
        rooms::carveCorridor(floor, placed[link.a], placed[link.b], random);
    }
    if (!rooms::addLoopCorridors(floor, placed, tree, neighbourLinks(sections), settings.loopPercent, random)) {
        return std::nullopt;
    }
    return floor;
}

} // namespace

GeneratedFloor BspGenerator::generate(std::uint64_t seed, int depth, const FloorSettings& settings) const
{
    SeededRandom random{rooms::mixSeed(seed, depth)};

    // A failed attempt partitions afresh from the same stream, so the result is still a pure
    // function of seed, depth and settings.
    constexpr int maxAttempts = 50;
    std::vector<Rect> placed;
    std::optional<Floor> layout;
    for (int attempt = 0; attempt < maxAttempts && !layout; ++attempt) {
        layout = tryLayout(settings, random, placed);
    }
    if (!layout) {
        throw std::invalid_argument("BspGenerator: settings leave no room for a looped floor");
    }
    return rooms::placeStartAndStair(std::move(*layout), placed, random);
}

} // namespace dungeon

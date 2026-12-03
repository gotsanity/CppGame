#pragma once

#include "World/Position.h"
#include "World/Region.h"
#include "World/Tile.h"

#include <vector>

namespace dungeon {

// A rectangular grid of tiles plus the regions (rooms, cave pockets) carved into it: one dungeon
// level. Squares outside the grid read as Wall and belong to no region.
class Floor {
public:
    // Creates a width x height floor filled with `fill` and no regions.
    Floor(int width, int height, Tile fill = Tile::Wall);

    int width() const { return width_; }
    int height() const { return height_; }

    bool contains(Position position) const;
    Tile tileAt(Position position) const;
    bool isWalkable(Position position) const;

    void setTile(Position position, Tile tile);

    // All regions, indexed by Region::id.
    const std::vector<Region>& regions() const { return regions_; }

    // The region containing `position`, or nullptr for corridors, walls and off-floor squares.
    const Region* regionAt(Position position) const;

    // Records `tiles` (on this floor, not already in a region) as a new region; returns its id.
    int addRegion(RegionKind kind, std::vector<Position> tiles);

    friend bool operator==(const Floor&, const Floor&) = default;

private:
    int width_;
    int height_;
    std::vector<Tile> tiles_;
    std::vector<Region> regions_;
    std::vector<int> regionIds_; // per square: index into regions_, or -1
};

} // namespace dungeon

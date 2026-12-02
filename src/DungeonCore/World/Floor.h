#pragma once

#include "World/Position.h"
#include "World/Tile.h"

#include <vector>

namespace dungeon {

// A rectangular grid of tiles: one dungeon level. Squares outside the grid read as Wall.
class Floor {
public:
    // Creates a width x height floor filled with `fill`.
    Floor(int width, int height, Tile fill = Tile::Wall);

    int width() const { return width_; }
    int height() const { return height_; }

    bool contains(Position position) const;
    Tile tileAt(Position position) const;
    bool isWalkable(Position position) const;

    void setTile(Position position, Tile tile);

private:
    int width_;
    int height_;
    std::vector<Tile> tiles_;
};

} // namespace dungeon

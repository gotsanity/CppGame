#pragma once

namespace dungeon {

// A grid square (or an offset between squares). x grows east, y grows south.
struct Position {
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(Position, Position) = default;

    friend constexpr Position operator+(Position a, Position b) { return {a.x + b.x, a.y + b.y}; }
};

} // namespace dungeon

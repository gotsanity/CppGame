#pragma once

#include "World/Position.h"

#include <vector>

namespace dungeon {

// Which squares of one floor the player has revealed. Owned per floor: a new floor gets a new,
// fully hidden RevealMap. Revealing only ever adds squares; nothing is hidden again.
class RevealMap {
public:
    // A width x height map with every square hidden.
    RevealMap(int width, int height);

    // False for hidden squares and for squares off the floor.
    bool isRevealed(Position position) const;

    // Marks `position` revealed; squares off the floor are ignored.
    void reveal(Position position);

    friend bool operator==(const RevealMap&, const RevealMap&) = default;

private:
    bool contains(Position position) const;

    int width_;
    int height_;
    std::vector<char> revealed_; // per square, row-major
};

} // namespace dungeon

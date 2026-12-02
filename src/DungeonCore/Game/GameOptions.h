#pragma once

#include "Data/ContentSet.h"

namespace dungeon {

// Everything a Game is built from besides its random source. Every field has a default,
// so new fields can be added without breaking existing call sites.
struct GameOptions {
    ContentSet content; // loaded with loadContent / loadContentDirectory (Data/ContentLoader.h)
};

} // namespace dungeon

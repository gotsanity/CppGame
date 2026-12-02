#pragma once

#include "World/Direction.h"

#include <variant>

namespace dungeon {

// Discrete player commands accepted by Game::submit. One struct per command; each gets a
// matching Game::handle overload. Add new commands by appending a struct and a variant entry.

// Step one square (exploration) in one of eight directions.
struct MoveCommand {
    Direction direction;
};

using Command = std::variant<
    MoveCommand>;

} // namespace dungeon

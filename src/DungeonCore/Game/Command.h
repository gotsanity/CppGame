#pragma once

#include "World/Direction.h"

#include <variant>

namespace dungeon {

// Discrete player commands accepted by Game::submit. One struct per command; each gets a
// matching Game::handle overload. Add new commands by appending a struct and a variant entry.

// Step one square now in one of eight directions, then keep stepping once per movement
// interval (as real time advances) until a StopMovingCommand or another move arrives.
struct MoveCommand {
    Direction direction;
};

// The movement key was released: stop repeating the held move.
struct StopMovingCommand {};

// Toggle pause. While paused, ticks don't advance the real-time simulation and moves are ignored.
struct PauseCommand {};

using Command = std::variant<
    MoveCommand,
    StopMovingCommand,
    PauseCommand>;

} // namespace dungeon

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

// Take the down-stair the player is standing on: the current floor is discarded and a new one
// is generated one level deeper. Refused anywhere but on the down-stair.
struct DescendCommand {};

using Command = std::variant<
    MoveCommand,
    StopMovingCommand,
    PauseCommand,
    DescendCommand>;

} // namespace dungeon

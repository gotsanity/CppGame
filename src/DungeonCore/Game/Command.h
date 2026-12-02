#pragma once

#include "World/Direction.h"

#include <optional>
#include <variant>

namespace dungeon {

// Discrete player commands accepted by Game::submit. One struct per command; each gets a
// matching Game::handle overload. Add new commands by appending a struct and a variant entry.

// Exploration: step one square now in one of eight directions, then keep stepping once per
// movement interval (as real time advances) until a StopMovingCommand or another move arrives.
// Combat: one step, paid from the turn's movement (no repeat); moving into a monster attacks it.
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

// Combat, on your turn: attack with your weapon, spending your action. Exploring: the same
// attack starts combat (a monster that hadn't noticed you is surprised). `target` is a monster id
// (MonsterView::id); without one, the nearest monster in reach (lowest id on a tie).
struct AttackCommand {
    std::optional<int> target;
};

// Combat, on your turn: end it, giving up whatever movement and actions are left.
struct EndTurnCommand {};

using Command = std::variant<
    MoveCommand,
    StopMovingCommand,
    PauseCommand,
    DescendCommand,
    AttackCommand,
    EndTurnCommand>;

} // namespace dungeon

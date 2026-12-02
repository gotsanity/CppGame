#pragma once

#include "Game/Command.h"

#include <array>
#include <chrono>
#include <optional>
#include <vector>

namespace dungeon::input {

// Turns key states into facade commands by polling the keyboard (key-state polling, so OS
// key-repeat never matters). Poll it often (every few ms) so chords resolve promptly.
//
// WASD resolve to one of eight directions: two keys pressed within the chord window give a
// diagonal. The facade only ever sees the result: MoveCommand when the held direction changes
// (the facade repeats it at the movement interval), StopMovingCommand when all keys are released.
// P toggles pause; the '.'/'>' key descends; F attacks (the nearest monster in reach); Space
// ends the turn in combat; Esc requests quit.
class KeyboardInput {
public:
    using Clock = std::chrono::steady_clock;

    explicit KeyboardInput(std::chrono::milliseconds chordWindow);

    // Reads the keyboard; returns the commands produced since the last poll.
    std::vector<Command> poll(Clock::time_point now);

    bool quitRequested() const { return quit_; }

private:
    struct Key {
        int virtualKey;
        bool down = false;
    };

    // The direction the currently held WASD keys spell, if any (opposite keys cancel out).
    std::optional<Direction> heldDirection() const;
    void emitIfChanged(std::optional<Direction> direction, std::vector<Command>& commands);

    std::chrono::milliseconds chordWindow_;
    std::array<Key, 4> wasd_{{{'W'}, {'A'}, {'S'}, {'D'}}};
    Key pause_{'P'};
    Key descend_{0xBE}; // VK_OEM_PERIOD: the '.' / '>' key, with or without Shift
    Key attack_{'F'};
    Key endTurn_{0x20}; // VK_SPACE

    // When the held key set last changed, while its direction is still being settled.
    std::optional<Clock::time_point> settlingSince_;
    // The last direction sent to the facade; nullopt-in-optional means "sent StopMoving",
    // an empty outer optional means "unknown" (forces the next resolution to be sent).
    std::optional<std::optional<Direction>> sent_;
    bool quit_ = false;
};

} // namespace dungeon::input

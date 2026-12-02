#pragma once

#include "Game/Command.h"

#include <vector>

namespace dungeon::input {

// Turns key states into facade commands by polling the keyboard once per tick.
// The walking skeleton steps once per key press (WASD, 4 directions); held-key repeat
// and diagonal chords belong here too (ticket 02) but are not implemented yet.
class KeyboardInput {
public:
    // Reads the keyboard; returns the commands produced since the last poll.
    std::vector<Command> poll();

    bool quitRequested() const { return quit_; }

private:
    struct Key {
        int virtualKey;
        Direction direction;
        bool wasDown = false;
    };

    Key keys_[4]{
        {'W', Direction::North},
        {'A', Direction::West},
        {'S', Direction::South},
        {'D', Direction::East},
    };
    bool quit_ = false;
};

} // namespace dungeon::input

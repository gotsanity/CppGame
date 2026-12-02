#pragma once

#include <array>
#include <vector>

namespace dungeon::input {

// Key presses for the menu screens (title, seed entry, character creation), where keys mean
// choices rather than movement. Polls the keyboard state like KeyboardInput and reports each key
// once, on the poll where it goes down.
class MenuInput {
public:
    // A pressed key: a digit '0'-'9', a letter 'A'-'Z', or one of the named keys below.
    static constexpr int enter = 0x0D;     // VK_RETURN
    static constexpr int backspace = 0x08; // VK_BACK
    static constexpr int escape = 0x1B;    // VK_ESCAPE

    MenuInput();

    // The keys pressed since the last poll (digits from the main row and the number pad both
    // come back as '0'-'9').
    std::vector<int> poll();

private:
    std::array<bool, 256> down_{};
};

} // namespace dungeon::input

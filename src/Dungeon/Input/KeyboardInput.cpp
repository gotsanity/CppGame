#include "Input/KeyboardInput.h"

#include <windows.h>

namespace dungeon::input {

namespace {

bool isDown(int virtualKey)
{
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

} // namespace

std::vector<Command> KeyboardInput::poll()
{
    std::vector<Command> commands;

    if (isDown(VK_ESCAPE)) {
        quit_ = true;
    }

    for (Key& key : keys_) {
        const bool down = isDown(key.virtualKey);
        if (down && !key.wasDown) {
            commands.emplace_back(MoveCommand{key.direction});
        }
        key.wasDown = down;
    }

    return commands;
}

} // namespace dungeon::input

#include "Input/MenuInput.h"

#include <windows.h>

#include <cstddef>

namespace dungeon::input {

namespace {

bool isDown(int virtualKey)
{
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

} // namespace

MenuInput::MenuInput()
{
    // Keys already held when the menu opens (e.g. the Enter that started a run) don't count.
    for (std::size_t key = 0; key < down_.size(); ++key) {
        down_[key] = isDown(static_cast<int>(key));
    }
}

std::vector<int> MenuInput::poll()
{
    std::vector<int> pressed;
    const auto check = [&](int virtualKey, int reported) {
        const bool now = isDown(virtualKey);
        bool& was = down_[static_cast<std::size_t>(virtualKey)];
        if (now && !was) {
            pressed.push_back(reported);
        }
        was = now;
    };
    for (int key = '0'; key <= '9'; ++key) {
        check(key, key);
        check(VK_NUMPAD0 + (key - '0'), key);
    }
    for (int key = 'A'; key <= 'Z'; ++key) {
        check(key, key);
    }
    check(VK_RETURN, enter);
    check(VK_BACK, backspace);
    check(VK_ESCAPE, escape);
    return pressed;
}

} // namespace dungeon::input

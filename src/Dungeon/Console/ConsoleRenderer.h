#pragma once

#include "Console/ScreenBuffer.h"

#include <windows.h>

namespace dungeon::console {

// Owns a dedicated console screen buffer of a fixed size and shows frames on it.
// Each frame is written with a single WriteConsoleOutputW call (Win32 double buffering),
// so the player never sees a half-drawn frame. Restores the original buffer on destruction.
class ConsoleRenderer {
public:
    ConsoleRenderer(int width, int height);
    ~ConsoleRenderer();

    ConsoleRenderer(const ConsoleRenderer&) = delete;
    ConsoleRenderer& operator=(const ConsoleRenderer&) = delete;

    void present(const ScreenBuffer& frame);

private:
    HANDLE original_;
    HANDLE screen_;
    SHORT width_;
    SHORT height_;
};

} // namespace dungeon::console

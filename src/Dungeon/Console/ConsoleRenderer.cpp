#include "Console/ConsoleRenderer.h"

#include <stdexcept>

namespace dungeon::console {

ConsoleRenderer::ConsoleRenderer(int width, int height)
    : original_{GetStdHandle(STD_OUTPUT_HANDLE)}
    , screen_{CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE, 0, nullptr, CONSOLE_TEXTMODE_BUFFER, nullptr)}
    , width_{static_cast<SHORT>(width)}
    , height_{static_cast<SHORT>(height)}
{
    if (screen_ == INVALID_HANDLE_VALUE) {
        throw std::runtime_error{"CreateConsoleScreenBuffer failed"};
    }

    // Shrink the window first so the buffer can be resized below its current window size,
    // then size the buffer and grow the window to match it exactly (no scroll bars).
    SMALL_RECT tiny{0, 0, 0, 0};
    SetConsoleWindowInfo(screen_, TRUE, &tiny);
    SetConsoleScreenBufferSize(screen_, COORD{width_, height_});
    SMALL_RECT full{0, 0, static_cast<SHORT>(width_ - 1), static_cast<SHORT>(height_ - 1)};
    SetConsoleWindowInfo(screen_, TRUE, &full);

    CONSOLE_CURSOR_INFO cursor{1, FALSE};
    SetConsoleCursorInfo(screen_, &cursor);

    SetConsoleActiveScreenBuffer(screen_);
}

ConsoleRenderer::~ConsoleRenderer()
{
    SetConsoleActiveScreenBuffer(original_);
    CloseHandle(screen_);
}

void ConsoleRenderer::present(const ScreenBuffer& frame)
{
    const COORD size{static_cast<SHORT>(frame.width()), static_cast<SHORT>(frame.height())};
    SMALL_RECT region{0, 0, static_cast<SHORT>(width_ - 1), static_cast<SHORT>(height_ - 1)};
    WriteConsoleOutputW(screen_, frame.data(), size, COORD{0, 0}, &region);
}

} // namespace dungeon::console

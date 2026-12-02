// Dungeon: the console executable. Owns the Win32 renderer, keyboard input and the fixed-rate
// main loop. It turns keys into commands and draws the Game facade's snapshot; no game rules here.

#include "Console/ConsoleRenderer.h"
#include "Console/ScreenBuffer.h"
#include "Core/SeededRandom.h"
#include "Display/ScreenLayout.h"
#include "Game/Game.h"
#include "Input/KeyboardInput.h"
#include "View/GameView.h"

#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <thread>

namespace {

constexpr int screenWidth = dungeon::layout::screen.width;
constexpr int screenHeight = dungeon::layout::screen.height;
constexpr int ticksPerSecond = 20;
constexpr std::chrono::nanoseconds tickLength = std::chrono::seconds{1} / ticksPerSecond;
// If the loop falls this far behind (e.g. the window was dragged), resync instead of catching up.
constexpr std::chrono::nanoseconds maxLag = tickLength * 5;

std::uint64_t freshSeed()
{
    return static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
}

void run()
{
    using clock = std::chrono::steady_clock;

    dungeon::Game game{std::make_unique<dungeon::SeededRandom>(freshSeed())};
    dungeon::console::ConsoleRenderer renderer{screenWidth, screenHeight};
    dungeon::console::ScreenBuffer frame{screenWidth, screenHeight};
    dungeon::input::KeyboardInput input;

    auto nextTick = clock::now();
    while (true) {
        for (const dungeon::Command& command : input.poll()) {
            game.submit(command);
        }
        if (input.quitRequested()) {
            break;
        }

        game.advanceTicks(1);

        dungeon::view::drawGame(frame, game.snapshot(), game.messages());
        renderer.present(frame);

        nextTick += tickLength;
        const auto now = clock::now();
        if (now - nextTick > maxLag) {
            nextTick = now;
        }
        std::this_thread::sleep_until(nextTick);
    }
}

} // namespace

int main()
{
    try {
        run();
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    }
}

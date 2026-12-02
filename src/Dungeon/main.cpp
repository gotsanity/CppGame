// Dungeon: the console executable. Owns the Win32 renderer, keyboard input and the fixed-rate
// main loop. It turns keys into commands and draws the Game facade's snapshot; no game rules here.

#include "Console/ConsoleRenderer.h"
#include "Console/ScreenBuffer.h"
#include "Core/SeededRandom.h"
#include "Data/ContentError.h"
#include "Data/ContentLoader.h"
#include "Display/ScreenLayout.h"
#include "Game/Game.h"
#include "Game/Settings.h"
#include "Input/KeyboardInput.h"
#include "View/GameView.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include <windows.h>

namespace {

constexpr int screenWidth = dungeon::layout::screen.width;
constexpr int screenHeight = dungeon::layout::screen.height;
// The keyboard is polled much more often than the simulation ticks, so chords resolve promptly.
constexpr std::chrono::milliseconds inputPollInterval{5};

std::uint64_t freshSeed()
{
    return static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
}

// The game data lives in data\ next to Dungeon.exe (the build copies the repo's data\ there).
std::filesystem::path dataDirectory()
{
    std::wstring path(MAX_PATH, L'\0');
    while (true) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) {
            return "data"; // fall back to the working directory
        }
        if (length < path.size()) {
            path.resize(length);
            return std::filesystem::path{path}.parent_path() / "data";
        }
        path.resize(path.size() * 2);
    }
}

void run()
{
    using clock = std::chrono::steady_clock;

    // Loaded before the renderer takes over the console, so a ContentError prints readably.
    dungeon::ContentSet content = dungeon::loadContentDirectory(dataDirectory());
    const dungeon::Settings settings = content.settings;
    const std::chrono::nanoseconds tickLength = std::chrono::seconds{1} / settings.ticksPerSecond;
    // If the loop falls this far behind (e.g. the window was dragged), resync instead of catching up.
    const std::chrono::nanoseconds maxLag = tickLength * 5;

    dungeon::Game game{std::make_unique<dungeon::SeededRandom>(freshSeed()), std::move(content)};
    dungeon::console::ConsoleRenderer renderer{screenWidth, screenHeight};
    dungeon::console::ScreenBuffer frame{screenWidth, screenHeight};
    dungeon::input::KeyboardInput input{std::chrono::milliseconds{settings.chordWindowMs}};

    auto nextTick = clock::now();
    while (true) {
        auto now = clock::now();
        for (const dungeon::Command& command : input.poll(now)) {
            game.submit(command);
        }
        if (input.quitRequested()) {
            break;
        }

        if (now >= nextTick) {
            game.advanceTicks(1);

            dungeon::view::drawGame(frame, game.snapshot(), game.messages());
            renderer.present(frame);

            nextTick += tickLength;
            now = clock::now();
            if (now - nextTick > maxLag) {
                nextTick = now;
            }
        }
        std::this_thread::sleep_until(std::min(nextTick, now + inputPollInterval));
    }
}

} // namespace

int main()
{
    try {
        run();
        return 0;
    }
    catch (const dungeon::ContentError& error) {
        std::cerr << "Invalid game data: " << error.what() << '\n';
        return 1;
    }
    catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    }
}

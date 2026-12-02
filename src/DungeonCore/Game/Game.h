#pragma once

#include "Core/RandomSource.h"
#include "Data/Config.h"
#include "Game/Command.h"
#include "Game/GameOptions.h"
#include "Game/MessageLog.h"
#include "Game/Snapshot.h"
#include "World/Floor.h"
#include "World/Position.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace dungeon {

// The facade over all game rules, and the only thing the executable talks to.
//   input:  submit(Command) for discrete player commands, advanceTicks(n) for real time
//   output: snapshot() (read-only state to draw) and messages() (the message log)
class Game {
public:
    // Every random decision draws from `random`; the same seed gives the same game.
    // `options` carries the loaded content (config + definitions); the defaults suit most tests.
    explicit Game(std::unique_ptr<RandomSource> random, GameOptions options = {});

    void submit(const Command& command);
    void advanceTicks(int ticks);

    Snapshot snapshot() const;
    const std::vector<std::string>& messages() const { return log_.lines(); }

    // The tuning values this game was built with (tick rate, movement interval, chord window, ...).
    const Config& config() const { return content_.config; }

private:
    void handle(const MoveCommand& command);

    std::unique_ptr<RandomSource> random_;
    ContentSet content_;
    Floor floor_;
    Position player_;
    std::uint64_t tick_ = 0;
    MessageLog log_;
};

} // namespace dungeon

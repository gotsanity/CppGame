#pragma once

#include "Core/RandomSource.h"
#include "Game/Command.h"
#include "Game/MessageLog.h"
#include "Game/PlayerStats.h"
#include "Game/Settings.h"
#include "Game/Snapshot.h"
#include "World/Floor.h"
#include "World/FloorGenerator.h"
#include "World/Position.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// The facade over all game rules, and the only thing the executable talks to.
//   input:  submit(Command) for discrete player commands, advanceTicks(n) for real time
//   output: snapshot() (read-only state to draw) and messages() (the message log)
class Game {
public:
    // Every random decision draws from `random`; the same seed gives the same game.
    // `settings` holds the timing values (movement interval, ...); defaults are the shipped tuning.
    explicit Game(std::unique_ptr<RandomSource> random, Settings settings = {});

    void submit(const Command& command);
    void advanceTicks(int ticks);

    Snapshot snapshot() const;
    const std::vector<std::string>& messages() const { return log_.lines(); }

private:
    void handle(const MoveCommand& command);
    void handle(const StopMovingCommand& command);
    void handle(const PauseCommand& command);

    void advanceOneTick();
    void stepPlayer(Direction direction, bool reportBump);

    Settings settings_;
    std::unique_ptr<RandomSource> random_;
    std::unique_ptr<FloorGenerator> generator_;
    Floor floor_;
    Position player_;
    std::uint64_t tick_ = 0;
    bool paused_ = false;
    std::optional<Direction> heldMove_;
    int ticksUntilNextStep_ = 0;
    MessageLog log_;
    PlayerStats stats_ = placeholderPlayerStats();
};

} // namespace dungeon

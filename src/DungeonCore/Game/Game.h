#pragma once

#include "Core/RandomSource.h"
#include "Data/ContentSet.h"
#include "Game/Command.h"
#include "Game/MessageLog.h"
#include "Game/PlayerStats.h"
#include "Game/Settings.h"
#include "Game/Snapshot.h"
#include "World/Floor.h"
#include "World/FloorGenerator.h"
#include "World/Position.h"
#include "World/RevealMap.h"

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
    // The content set is otherwise empty: fine for tests that need no definitions.
    explicit Game(std::unique_ptr<RandomSource> random, Settings settings = {});
    // `content` is everything loaded from the JSON data files (Data/ContentLoader.h),
    // including the settings from config.json.
    Game(std::unique_ptr<RandomSource> random, ContentSet content);

    void submit(const Command& command);
    void advanceTicks(int ticks);

    Snapshot snapshot() const;
    const std::vector<std::string>& messages() const { return log_.lines(); }

    // The tuning values this game was built with (tick rate, movement interval, chord window, ...).
    const Settings& settings() const { return content_.settings; }

    // How far the player reveals outside rooms. Starts at Settings::revealRadius; a character trait
    // overrides it (Elf Keen Senses: 5) through setPlayerRevealRadius, which takes effect from the
    // player's next step and lasts across floors.
    int playerRevealRadius() const { return revealRadius_; }
    void setPlayerRevealRadius(int radius);

private:
    void handle(const MoveCommand& command);
    void handle(const StopMovingCommand& command);
    void handle(const PauseCommand& command);
    void handle(const DescendCommand& command);

    // Generates the floor at `depth` (seeded from the run seed + depth), replacing the current
    // one, and puts the player on its start square. The one place floors are created. The new
    // floor starts hidden except for what the player reveals from the start.
    void enterFloor(int depth);
    void advanceOneTick();
    // Reveals around the player: inside a Room, the whole room and its walls; anywhere else
    // (corridors, caves), every square within the player's reveal radius.
    void revealAroundPlayer();
    void stepPlayer(Direction direction, bool reportBump);

    std::unique_ptr<RandomSource> random_;
    ContentSet content_;
    std::unique_ptr<FloorGenerator> generator_;
    std::uint64_t runSeed_; // every floor's seed derives from this and its depth
    int depth_ = 1;         // the depth rating: the current floor's level, starting at 1
    Floor floor_;
    RevealMap revealed_; // reveal state of floor_; enterFloor replaces both together
    Position player_;
    int revealRadius_ = 0; // set from settings in the constructor
    std::uint64_t tick_ = 0;
    bool paused_ = false;
    std::optional<Direction> heldMove_;
    int ticksUntilNextStep_ = 0;
    MessageLog log_;
    PlayerStats stats_ = placeholderPlayerStats();
};

} // namespace dungeon

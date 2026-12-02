#include "Game/Game.h"

#include "World/StarterRoom.h"

#include <cassert>
#include <cstddef>
#include <utility>
#include <variant>
#include <vector>

namespace dungeon {

namespace {

// Picks a uniformly random walkable square. The floor must contain at least one.
Position randomWalkablePosition(const Floor& floor, RandomSource& random)
{
    std::vector<Position> walkable;
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            if (floor.isWalkable({x, y})) {
                walkable.push_back({x, y});
            }
        }
    }
    assert(!walkable.empty());
    const int last = static_cast<int>(walkable.size()) - 1;
    return walkable[static_cast<std::size_t>(random.uniformInt(0, last))];
}

} // namespace

Game::Game(std::unique_ptr<RandomSource> random, Settings settings)
    : Game{std::move(random), ContentSet{settings}}
{
}

Game::Game(std::unique_ptr<RandomSource> random, ContentSet content)
    : random_{std::move(random)}
    , content_{std::move(content)}
    , floor_{makeStarterRoom()}
    , player_{randomWalkablePosition(floor_, *random_)}
{
    log_.add("You enter the dungeon.");
}

void Game::submit(const Command& command)
{
    std::visit([this](const auto& concrete) { handle(concrete); }, command);
}

void Game::advanceTicks(int ticks)
{
    assert(ticks >= 0);
    if (paused_) {
        return;
    }
    for (int i = 0; i < ticks; ++i) {
        advanceOneTick();
    }
}

void Game::advanceOneTick()
{
    ++tick_;
    if (heldMove_ && --ticksUntilNextStep_ <= 0) {
        stepPlayer(*heldMove_, false);
        ticksUntilNextStep_ = settings().ticksFor(settings().moveIntervalMs);
    }
}

Snapshot Game::snapshot() const
{
    return Snapshot{floor_, player_, tick_, stats_, paused_};
}

void Game::handle(const MoveCommand& command)
{
    if (paused_) {
        return;
    }
    stepPlayer(command.direction, true);
    heldMove_ = command.direction;
    ticksUntilNextStep_ = settings().ticksFor(settings().moveIntervalMs);
}

void Game::handle(const StopMovingCommand&)
{
    heldMove_.reset();
}

void Game::handle(const PauseCommand&)
{
    paused_ = !paused_;
    heldMove_.reset();
}

void Game::stepPlayer(Direction direction, bool reportBump)
{
    const Position target = player_ + offsetOf(direction);
    if (!floor_.isWalkable(target)) {
        if (reportBump) {
            log_.add("You bump into a wall.");
        }
        return;
    }
    player_ = target;
}

} // namespace dungeon

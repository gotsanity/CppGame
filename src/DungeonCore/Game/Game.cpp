#include "Game/Game.h"

#include "World/RoomsAndCorridorsGenerator.h"

#include <cassert>
#include <cstdint>
#include <utility>
#include <variant>

namespace dungeon {

namespace {

constexpr int firstDepth = 1;

// A floor seed drawn from the game's random source, so the game seed fixes every floor.
std::uint64_t drawFloorSeed(RandomSource& random)
{
    const auto high = static_cast<std::uint64_t>(random.uniformInt(0, 0x7FFFFFFF));
    const auto low = static_cast<std::uint64_t>(random.uniformInt(0, 0x7FFFFFFF));
    return (high << 31) | low;
}

} // namespace

Game::Game(std::unique_ptr<RandomSource> random, Settings settings)
    : Game{std::move(random), ContentSet{settings}}
{
}

Game::Game(std::unique_ptr<RandomSource> random, ContentSet content)
    : random_{std::move(random)}
    , content_{std::move(content)}
    , generator_{std::make_unique<RoomsAndCorridorsGenerator>()}
    , floor_{1, 1}
{
    GeneratedFloor first = generator_->generate(drawFloorSeed(*random_), firstDepth, settings().floor);
    floor_ = std::move(first.floor);
    player_ = first.start;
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

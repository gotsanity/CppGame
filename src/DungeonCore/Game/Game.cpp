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

Game::Game(std::unique_ptr<RandomSource> random, GameOptions options)
    : random_{std::move(random)}
    , content_{std::move(options.content)}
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
    tick_ += static_cast<std::uint64_t>(ticks);
}

Snapshot Game::snapshot() const
{
    return Snapshot{floor_, player_, tick_};
}

void Game::handle(const MoveCommand& command)
{
    const Position target = player_ + offsetOf(command.direction);
    if (!floor_.isWalkable(target)) {
        log_.add("You bump into a wall.");
        return;
    }
    player_ = target;
}

} // namespace dungeon

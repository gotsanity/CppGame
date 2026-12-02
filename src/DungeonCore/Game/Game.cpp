#include "Game/Game.h"

#include "World/RoomsAndCorridorsGenerator.h"

#include <cassert>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

namespace dungeon {

namespace {

constexpr int firstDepth = 1;

// The run seed: drawn once from the game's random source, so the game seed fixes every floor.
std::uint64_t drawRunSeed(RandomSource& random)
{
    const auto high = static_cast<std::uint64_t>(random.uniformInt(0, 0x7FFFFFFF));
    const auto low = static_cast<std::uint64_t>(random.uniformInt(0, 0x7FFFFFFF));
    return (high << 31) | low;
}

// The seed of the floor at `depth`: a pure function of the run seed and the depth (a SplitMix64
// finaliser over both), so every floor of a run is reproducible however many random draws the
// floors above it consumed.
std::uint64_t floorSeedFor(std::uint64_t runSeed, int depth)
{
    std::uint64_t z = runSeed + 0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(depth);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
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
    , runSeed_{drawRunSeed(*random_)}
    , floor_{1, 1}
    , revealed_{1, 1}
    , revealRadius_{content_.settings.revealRadius}
{
    enterFloor(firstDepth);
    log_.add("You enter the dungeon.");
}

void Game::enterFloor(int depth)
{
    const std::uint64_t seed = floorSeedFor(runSeed_, depth);
    GeneratedFloor generated = generator_->generate(seed, depth, settings().floor);
    floor_ = std::move(generated.floor); // the previous floor is discarded: there is no way back up
    revealed_ = RevealMap{floor_.width(), floor_.height()}; // a new floor starts fully hidden
    player_ = generated.start;
    depth_ = depth;
    revealAroundPlayer();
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

void Game::setPlayerRevealRadius(int radius)
{
    assert(radius > 0);
    revealRadius_ = radius;
}

void Game::revealAroundPlayer()
{
    const Region* region = floor_.regionAt(player_);
    if (region != nullptr && region->kind == RegionKind::Room) {
        // A room's tiles exclude its walls, so reveal every square touching the room as well.
        for (const Position tile : region->tiles) {
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    revealed_.reveal({tile.x + dx, tile.y + dy});
                }
            }
        }
        return;
    }
    const int radius = revealRadius_;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx * dx + dy * dy <= radius * radius) {
                revealed_.reveal({player_.x + dx, player_.y + dy});
            }
        }
    }
}

Snapshot Game::snapshot() const
{
    PlayerStats stats = stats_;
    stats.depth = depth_;
    return Snapshot{floor_, revealed_, player_, tick_, stats, paused_};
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

void Game::handle(const DescendCommand&)
{
    if (paused_) {
        return;
    }
    if (floor_.tileAt(player_) != Tile::DownStair) {
        log_.add("There is no way down here.");
        return;
    }
    enterFloor(depth_ + 1);
    log_.add("You descend to depth " + std::to_string(depth_) + ".");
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
    revealAroundPlayer();
}

} // namespace dungeon

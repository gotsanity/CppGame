// Revealing the map: rooms reveal whole on entry, corridors (and caves) reveal by radius,
// and revealed squares stay revealed.

#include "Support/FloorChecks.h"
#include "Support/Stairs.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdlib>

namespace dungeon::test {
namespace {

// Room-reveal tests need room-based floors; caves (all regions, radius reveal) are covered below.
Settings roomFloorsOnly(Settings settings = {})
{
    settings.floor.generatorWeights.caves = 0;
    return settings;
}

// True if `square` is one of `room`'s squares or a square touching one (its walls).
bool inRoomOrItsWalls(const Floor& floor, const Region& room, Position square)
{
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const Region* region = floor.regionAt({square.x + dx, square.y + dy});
            if (region != nullptr && region->id == room.id) {
                return true;
            }
        }
    }
    return false;
}

int revealedCount(const Snapshot& snapshot)
{
    int count = 0;
    for (int y = 0; y < snapshot.floor.height(); ++y) {
        for (int x = 0; x < snapshot.floor.width(); ++x) {
            count += snapshot.revealed.isRevealed({x, y}) ? 1 : 0;
        }
    }
    return count;
}

TEST(Reveal, ANewGameRevealsExactlyTheStartingRoomAndItsWalls)
{
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        const Snapshot snapshot = makeGame(seed, roomFloorsOnly()).snapshot();
        const Floor& floor = snapshot.floor;
        const Region* room = floor.regionAt(snapshot.playerPosition);
        ASSERT_NE(room, nullptr);

        for (int y = 0; y < floor.height(); ++y) {
            for (int x = 0; x < floor.width(); ++x) {
                EXPECT_EQ(snapshot.revealed.isRevealed({x, y}), inRoomOrItsWalls(floor, *room, {x, y}))
                    << "seed " << seed << " square " << x << "," << y;
            }
        }
        EXPECT_GT(revealedCount(snapshot), static_cast<int>(room->tiles.size())) << "walls are revealed too";
    }
}

// Walks the shortest path towards `goal` one square at a time, stopping early once `arrived` holds
// for the snapshot after a step. Returns the snapshot where it stopped.
template <typename Predicate>
Snapshot walkTowardsUntil(Game& game, Position goal, Predicate arrived)
{
    const Snapshot start = game.snapshot();
    for (const Position step : shortestPathSteps(start.floor, start.playerPosition, goal)) {
        walkSteps(game, {step});
        const Snapshot now = game.snapshot();
        if (arrived(now)) {
            return now;
        }
    }
    return game.snapshot();
}

TEST(Reveal, SteppingIntoARoomRevealsAllOfItAndItsWalls)
{
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        Game game = makeGame(seed, roomFloorsOnly());
        const Snapshot before = game.snapshot();
        // The down-stair sits in the room farthest from the start.
        const Position stair = squaresWithTile(before.floor, Tile::DownStair).front();
        const Region* target = before.floor.regionAt(stair);
        ASSERT_NE(target, nullptr);
        ASSERT_FALSE(before.revealed.isRevealed(stair)) << "seed " << seed;

        const Snapshot inside = walkTowardsUntil(game, stair, [&](const Snapshot& now) {
            const Region* here = now.floor.regionAt(now.playerPosition);
            return here != nullptr && here->id == target->id;
        });

        ASSERT_EQ(inside.floor.regionAt(inside.playerPosition)->id, target->id) << "seed " << seed;
        for (int y = 0; y < inside.floor.height(); ++y) {
            for (int x = 0; x < inside.floor.width(); ++x) {
                if (inRoomOrItsWalls(inside.floor, *target, {x, y})) {
                    EXPECT_TRUE(inside.revealed.isRevealed({x, y})) << "seed " << seed << " square " << x << "," << y;
                }
            }
        }
    }
}

// The corridor square (walkable, in no region) the fewest steps from the player.
Position nearestCorridorSquare(const Snapshot& snapshot)
{
    const Grid<int> distance = pathDistances(snapshot.floor, snapshot.playerPosition);
    Position nearest = snapshot.playerPosition;
    int best = unreachable;
    for (int y = 0; y < snapshot.floor.height(); ++y) {
        for (int x = 0; x < snapshot.floor.width(); ++x) {
            const Position square{x, y};
            if (snapshot.floor.isWalkable(square) && snapshot.floor.regionAt(square) == nullptr &&
                distance[square] < best) {
                best = distance[square];
                nearest = square;
            }
        }
    }
    return nearest;
}

bool withinRadius(Position centre, Position square, int radius)
{
    const int dx = square.x - centre.x;
    const int dy = square.y - centre.y;
    return dx * dx + dy * dy <= radius * radius;
}

// Leaves the starting room for the nearest corridor square, then checks that exactly the starting
// room (with walls) plus the squares within `radius` of the player are revealed.
void expectCorridorRevealsWithinRadius(Game& game, int radius, std::uint64_t seed)
{
    const Snapshot start = game.snapshot();
    const Region startRoom = *start.floor.regionAt(start.playerPosition);

    const Snapshot inCorridor = walkTowardsUntil(game, nearestCorridorSquare(start), [](const Snapshot& now) {
        return now.floor.regionAt(now.playerPosition) == nullptr;
    });
    ASSERT_EQ(inCorridor.floor.regionAt(inCorridor.playerPosition), nullptr) << "seed " << seed;

    for (int y = 0; y < inCorridor.floor.height(); ++y) {
        for (int x = 0; x < inCorridor.floor.width(); ++x) {
            const Position square{x, y};
            const bool expected = inRoomOrItsWalls(inCorridor.floor, startRoom, square) ||
                                  withinRadius(inCorridor.playerPosition, square, radius);
            EXPECT_EQ(inCorridor.revealed.isRevealed(square), expected)
                << "seed " << seed << " square " << x << "," << y << " player " << inCorridor.playerPosition.x
                << "," << inCorridor.playerPosition.y;
        }
    }
}

TEST(Reveal, InACorridorSquaresWithinRadius3AreRevealedByDefault)
{
    for (std::uint64_t seed = 0; seed < 5; ++seed) {
        Game game = makeGame(seed, roomFloorsOnly());
        expectCorridorRevealsWithinRadius(game, 3, seed);
    }
}

TEST(Reveal, RevealedSquaresStayRevealedAsThePlayerWalksOn)
{
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        Game game = makeGame(seed, roomFloorsOnly());
        Snapshot previous = game.snapshot();
        const Position stair = squaresWithTile(previous.floor, Tile::DownStair).front();
        const std::vector<Position> path = shortestPathSteps(previous.floor, previous.playerPosition, stair);
        ASSERT_FALSE(path.empty());

        for (const Position step : path) {
            walkSteps(game, {step});
            const Snapshot now = game.snapshot();
            for (int y = 0; y < now.floor.height(); ++y) {
                for (int x = 0; x < now.floor.width(); ++x) {
                    if (previous.revealed.isRevealed({x, y})) {
                        ASSERT_TRUE(now.revealed.isRevealed({x, y})) << "seed " << seed << " square " << x << "," << y;
                    }
                }
            }
            previous = now;
        }
        // At the stair, far from the start: the starting square is still revealed, and the walk revealed more.
        EXPECT_TRUE(previous.revealed.isRevealed(makeGame(seed, roomFloorsOnly()).snapshot().playerPosition));
        EXPECT_GT(revealedCount(previous), revealedCount(makeGame(seed, roomFloorsOnly()).snapshot()));
    }
}

TEST(Reveal, DescendingLeavesTheNewFloorHiddenApartFromTheArrivalRoom)
{
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        Game game = makeGame(seed, roomFloorsOnly());
        const Snapshot arrived = descendOnce(game);
        ASSERT_EQ(arrived.stats.depth, 2);
        const Floor& floor = arrived.floor;
        const Region* room = floor.regionAt(arrived.playerPosition);
        ASSERT_NE(room, nullptr);

        for (int y = 0; y < floor.height(); ++y) {
            for (int x = 0; x < floor.width(); ++x) {
                EXPECT_EQ(arrived.revealed.isRevealed({x, y}), inRoomOrItsWalls(floor, *room, {x, y}))
                    << "seed " << seed << " square " << x << "," << y;
            }
        }
    }
}

TEST(Reveal, TheConfiguredRadiusIsUsed)
{
    Settings settings{};
    settings.revealRadius = 2;
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        Game game = makeGame(seed, roomFloorsOnly(settings));
        expectCorridorRevealsWithinRadius(game, 2, seed);
    }
}

TEST(Reveal, ACharacterCanHaveItsOwnRevealRadius)
{
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        Game game = makeGame(seed, roomFloorsOnly());
        game.setPlayerRevealRadius(5); // e.g. an Elf's Keen Senses
        EXPECT_EQ(game.playerRevealRadius(), 5);
        expectCorridorRevealsWithinRadius(game, 5, seed);
    }
}

TEST(Reveal, ThePlayerStartsWithTheConfiguredRadius)
{
    Settings settings{};
    settings.revealRadius = 4;
    EXPECT_EQ(makeGame(1, settings).playerRevealRadius(), 4);
}

Settings caveFloorsOnly()
{
    Settings settings{};
    settings.floor.generatorWeights.roomsAndCorridors = 0;
    settings.floor.generatorWeights.bsp = 0;
    settings.floor.generatorWeights.caves = 1;
    return settings;
}

// Caves reveal by radius like corridors, never a whole region at once.
TEST(Reveal, OnACaveFloorOnlySquaresWithinTheRadiusAreRevealed)
{
    for (std::uint64_t seed = 0; seed < 3; ++seed) {
        Game game = makeGame(seed, caveFloorsOnly());
        const Snapshot start = game.snapshot();
        const Region* cave = start.floor.regionAt(start.playerPosition);
        ASSERT_NE(cave, nullptr);
        ASSERT_EQ(cave->kind, RegionKind::Cave);

        for (int y = 0; y < start.floor.height(); ++y) {
            for (int x = 0; x < start.floor.width(); ++x) {
                EXPECT_EQ(start.revealed.isRevealed({x, y}), withinRadius(start.playerPosition, {x, y}, 3))
                    << "seed " << seed << " square " << x << "," << y;
            }
        }

        // Walking on reveals around each new square and keeps what was already revealed.
        const Snapshot walked = walkTowardsUntil(game, downStairOf(game), [&](const Snapshot& now) {
            return std::abs(now.playerPosition.x - start.playerPosition.x) +
                       std::abs(now.playerPosition.y - start.playerPosition.y) >=
                   6;
        });
        for (int y = 0; y < walked.floor.height(); ++y) {
            for (int x = 0; x < walked.floor.width(); ++x) {
                const Position square{x, y};
                if (withinRadius(start.playerPosition, square, 3) || withinRadius(walked.playerPosition, square, 3)) {
                    EXPECT_TRUE(walked.revealed.isRevealed(square)) << "seed " << seed << " square " << x << "," << y;
                }
            }
        }
    }
}

} // namespace
} // namespace dungeon::test

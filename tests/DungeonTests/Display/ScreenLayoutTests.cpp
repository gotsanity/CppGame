#include "Display/ScreenLayout.h"
#include "Display/Viewport.h"
#include "Support/FloorChecks.h"
#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

bool inside(const ScreenRect& outer, const ScreenRect& inner)
{
    return inner.left >= outer.left && inner.top >= outer.top && inner.right() <= outer.right()
        && inner.bottom() <= outer.bottom();
}

bool overlaps(const ScreenRect& a, const ScreenRect& b)
{
    return a.left < b.right() && b.left < a.right() && a.top < b.bottom() && b.top < a.bottom();
}

TEST(ScreenLayout, TheConsoleIsFixedAt120By40)
{
    EXPECT_EQ(layout::screen.width, 120);
    EXPECT_EQ(layout::screen.height, 40);
}

TEST(ScreenLayout, MapStatsPanelAndLogFitOnScreenWithoutOverlapping)
{
    EXPECT_TRUE(inside(layout::screen, layout::map));
    EXPECT_TRUE(inside(layout::screen, layout::statsPanel));
    EXPECT_TRUE(inside(layout::screen, layout::messageLog));
    EXPECT_FALSE(overlaps(layout::map, layout::statsPanel));
    EXPECT_FALSE(overlaps(layout::map, layout::messageLog));
    EXPECT_FALSE(overlaps(layout::statsPanel, layout::messageLog));
}

TEST(ScreenLayout, TheStatsPanelIsRightOfTheMapAndTheLogIsAlongTheBottom)
{
    EXPECT_GE(layout::statsPanel.left, layout::map.right());
    EXPECT_EQ(layout::statsPanel.right(), layout::screen.right());
    EXPECT_GE(layout::messageLog.top, layout::map.bottom());
    EXPECT_EQ(layout::messageLog.bottom(), layout::screen.bottom());
    EXPECT_EQ(layout::messageLog.width, layout::screen.width);
}

TEST(ScreenLayout, TheStartingFloorIsLargerThanTheMapViewSoItScrolls)
{
    const Snapshot snapshot = makeGame().snapshot();

    EXPECT_GT(snapshot.floor.width(), layout::map.width);
    EXPECT_GT(snapshot.floor.height(), layout::map.height);
}

TEST(ScreenLayout, WalkingAcrossTheStartingFloorScrollsTheMapView)
{
    Game game = makeGame();
    const auto viewFor = [](const Snapshot& snapshot) {
        return Viewport::centredOn(
            snapshot.playerPosition, snapshot.floor.width(), snapshot.floor.height(), layout::map.width,
            layout::map.height);
    };

    // Walk to the reachable square horizontally farthest from the start.
    const Snapshot before = game.snapshot();
    Position target = before.playerPosition;
    for (int y = 0; y < before.floor.height(); ++y) {
        for (int x = 0; x < before.floor.width(); ++x) {
            if (before.floor.isWalkable({x, y}) &&
                std::abs(x - before.playerPosition.x) > std::abs(target.x - before.playerPosition.x)) {
                target = {x, y};
            }
        }
    }
    const std::vector<Position> steps = shortestPathSteps(before.floor, before.playerPosition, target);
    ASSERT_FALSE(steps.empty());
    walkSteps(game, steps);
    ASSERT_EQ(game.snapshot().playerPosition, target);

    EXPECT_NE(viewFor(game.snapshot()).origin().x, viewFor(before).origin().x);
}

TEST(MessageLogView, ShowsTheLatestLinesWithTheNewestAtTheBottom)
{
    Game game = makeGame();
    moveRepeatedly(game, Direction::North, game.snapshot().floor.height() + 3); // ends with several bumps
    const std::size_t total = game.messages().size();
    ASSERT_GE(total, 4u);

    const std::vector<std::string> latestTwo = recentMessages(game.messages(), 2);
    const std::vector<std::string> all = recentMessages(game.messages(), static_cast<int>(total));

    EXPECT_EQ(latestTwo, (std::vector<std::string>{"You bump into a wall.", "You bump into a wall."}));
    EXPECT_EQ(all.front(), "You enter the dungeon.");
    EXPECT_EQ(all.back(), "You bump into a wall.");
}

TEST(MessageLogView, ShowsEverythingWhenTheLogIsShorterThanThePanel)
{
    const Game game = makeGame();

    const std::vector<std::string> shown = recentMessages(game.messages(), layout::messageLog.height);

    EXPECT_EQ(shown, (std::vector<std::string>{"You enter the dungeon."}));
}

} // namespace
} // namespace dungeon::test

#include "Display/Viewport.h"

#include <gtest/gtest.h>

namespace dungeon::test {
namespace {

constexpr int floorWidth = 200;
constexpr int floorHeight = 100;
constexpr int viewWidth = 90;
constexpr int viewHeight = 33;

Viewport centredOn(Position focus)
{
    return Viewport::centredOn(focus, floorWidth, floorHeight, viewWidth, viewHeight);
}

TEST(Viewport, AwayFromTheEdgesThePlayerIsInTheMiddleOfTheView)
{
    const Viewport view = centredOn({100, 50});

    EXPECT_EQ(view.origin(), (Position{55, 34}));
    EXPECT_EQ(view.toScreen({100, 50}), (Position{45, 16}));
}

TEST(Viewport, MovingThePlayerScrollsTheView)
{
    EXPECT_EQ(centredOn({101, 49}).origin(), (Position{56, 33}));
}

TEST(Viewport, ClampsAtTheTopLeftCornerOfTheFloor)
{
    const Viewport view = centredOn({3, 2});

    EXPECT_EQ(view.origin(), (Position{0, 0}));
    EXPECT_EQ(view.toScreen({3, 2}), (Position{3, 2}));
}

TEST(Viewport, ClampsAtTheBottomRightCornerOfTheFloor)
{
    const Viewport view = centredOn({199, 99});

    EXPECT_EQ(view.origin(), (Position{110, 67}));
    EXPECT_EQ(view.toScreen({199, 99}), (Position{89, 32}));
}

TEST(Viewport, AFloorSmallerThanTheViewIsCentredWithPadding)
{
    const Viewport view = Viewport::centredOn({5, 5}, 30, 12, viewWidth, viewHeight);

    // (90 - 30) / 2 = 30 columns of padding to the left, (33 - 12) / 2 = 10 rows above.
    EXPECT_EQ(view.origin(), (Position{-30, -10}));
    EXPECT_EQ(view.toScreen({0, 0}), (Position{30, 10}));
}

TEST(Viewport, TheFocusIsAlwaysOnScreen)
{
    for (int y = 0; y < floorHeight; ++y) {
        for (int x = 0; x < floorWidth; ++x) {
            const Position screen = centredOn({x, y}).toScreen({x, y});
            ASSERT_TRUE(screen.x >= 0 && screen.x < viewWidth && screen.y >= 0 && screen.y < viewHeight)
                << "focus " << x << "," << y;
        }
    }
}

TEST(Viewport, MapsScreenCellsBackToFloorSquares)
{
    const Viewport view = centredOn({100, 50});

    EXPECT_EQ(view.toFloor({0, 0}), (Position{55, 34}));
    EXPECT_EQ(view.toFloor({45, 16}), (Position{100, 50}));
}

} // namespace
} // namespace dungeon::test

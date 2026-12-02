// Area of effect (spec story 68): an area effect covers its target's square and the 8 squares
// around it. No action with an area exists before spells (#25), so this checks the targeting
// module's area rule directly; the facade's preview (Snapshot::targeting->area / affected) is
// built from it.

#include "Combat/Targeting.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace dungeon::test {
namespace {

using ::testing::ElementsAre;
using ::testing::IsEmpty;

// A 5x4 floor: walls all round, open inside except a wall at (3,1).
Floor smallRoom()
{
    Floor floor{5, 4};
    for (int y = 1; y <= 2; ++y) {
        for (int x = 1; x <= 3; ++x) {
            floor.setTile({x, y}, Tile::Floor);
        }
    }
    floor.setTile({3, 1}, Tile::Wall);
    return floor;
}

TEST(AreaOfEffect, CoversTheTargetAndTheWalkableSquaresAroundIt)
{
    EXPECT_THAT(areaOfEffect(smallRoom(), {2, 1}, 1),
        ElementsAre(Position{1, 1}, Position{2, 1}, Position{1, 2}, Position{2, 2}, Position{3, 2}));
}

TEST(AreaOfEffect, ASingleTargetActionHasNoArea)
{
    EXPECT_THAT(areaOfEffect(smallRoom(), {2, 1}, 0), IsEmpty());
}

} // namespace
} // namespace dungeon::test

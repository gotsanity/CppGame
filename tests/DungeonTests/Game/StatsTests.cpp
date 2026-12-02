#include "Support/TestGame.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

TEST(Stats, ANewRunStartsOnTheFirstFloorAtLevelOne)
{
    const PlayerStats stats = makeGame().snapshot().stats;

    EXPECT_EQ(stats.depth, 1);
    EXPECT_EQ(stats.level, 1);
    EXPECT_EQ(stats.xp, 0);
    EXPECT_EQ(stats.gold, 0);
}

TEST(Stats, ANewRunStartsAtFullHealthWithAnArmourClass)
{
    const PlayerStats stats = makeGame().snapshot().stats;

    EXPECT_GT(stats.maxHp, 0);
    EXPECT_EQ(stats.hp, stats.maxHp);
    EXPECT_GT(stats.armourClass, 0);
}

TEST(Stats, ListsEveryEquipmentSlotInOrder)
{
    const PlayerStats stats = makeGame().snapshot().stats;

    std::vector<std::string> slots;
    for (const EquippedItem& item : stats.equipment) {
        slots.push_back(item.slot);
    }

    const std::vector<std::string> expected{"Main hand", "Off hand", "Armour", "Cloak", "Amulet", "Ring", "Ring"};
    EXPECT_EQ(slots, expected);
}

} // namespace
} // namespace dungeon::test

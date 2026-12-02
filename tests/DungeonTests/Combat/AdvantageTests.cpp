// Advantage (5e): roll two d20s and use the higher. The player has advantage on attacks against a
// monster that hasn't noticed them or is surprised; advantage and disadvantage cancel out.

#include "Support/CombatTestSupport.h"
#include "Support/ItemTestSupport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

// A goblin (AC 12, 30 HP) that never notices you on its own, next to you.
StagedFight obliviousGoblinNextToYou(const StagedOptions& options = {})
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = 0;
    goblin.hitPoints = 30;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, goblin.json(), options);
    fight.game.setPlayerCharacter(testHero());
    return fight;
}

TEST(Advantage, AttackingAMonsterThatHasNotNoticedYouRollsTwoDiceAndKeepsTheHigher)
{
    StagedFight fight = obliviousGoblinNextToYou();
    fight.dice.forceD20(20); // your initiative
    fight.dice.forceD20(1);  // the goblin's
    fight.dice.forceD20(2);  // your attack: two d20s, 2 and 15
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin: 15 + 5 = 20 vs AC 12, advantage (2 dropped), hit for 7 (1d8+3: 4 + 3)."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Advantage, ASurprisedMonsterIsStillAttackedWithAdvantageUntilItsTurnIsLost)
{
    StagedFight fight = obliviousGoblinNextToYou();
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.dice.forceD20(1); // the opening attack misses even with advantage
    fight.dice.forceD20(1);
    fight.game.submit(AttackCommand{});
    ASSERT_EQ(fight.dice.pending(), 0u);

    fight.game.submit(EndTurnCommand{}); // the goblin loses its turn to surprise
    ASSERT_THAT(fight.game.messages(), Contains("The goblin is surprised and loses its turn."));

    fight.dice.forceD20(10); // round 2: one die only
    fight.dice.forceDie(8, 1);
    fight.game.submit(AttackCommand{});
    EXPECT_THAT(fight.game.messages(), Contains("You attack the goblin: 10 + 5 = 15 vs AC 12, hit for 4 (1d8+3: 1 + 3)."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(Advantage, AdvantageAndDisadvantageCancelOut)
{
    StagedFight fight = obliviousGoblinNextToYou(withItems(itemsFile(R"j(
        { "id": "greatsword", "name": "Greatsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "2d6", "properties": ["heavy", "twoHanded"] } })j")));
    PlayerCharacter halfling = testHero();
    halfling.small = true; // heavy weapons: disadvantage
    fight.game.setPlayerCharacter(halfling);
    ASSERT_TRUE(fight.game.giveItem("greatsword"));
    fight.game.submit(EquipCommand{0});

    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.dice.forceD20(9); // one die: neither advantage nor disadvantage
    fight.dice.forceDie(6, 1);
    fight.dice.forceDie(6, 1);
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin: 9 + 5 = 14 vs AC 12, hit for 5 (2d6+3: 1 + 1 + 3)."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

} // namespace
} // namespace dungeon::test

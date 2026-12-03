// Elf Keen Senses (races.json trait): reveal radius 5, and +2 detection range. "+2 detection
// range" means the elf notices monsters 2 squares before they notice it: every monster's
// detection radius against a Keen Senses character is 2 smaller, so a monster with radius 6
// must come within 4 squares (line of sight still required) to spot an elf.
// Easier surprise: in a fight's first round, an elf's attack surprises a monster that hasn't had
// its turn yet, even one that has noticed the elf (it loses that first turn). Monsters that have
// already acted, and every monster from round 2 on, are not surprised.

#include "Support/StagedGame.h"
#include "Support/TestGame.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace dungeon::test {
namespace {

const AbilityScores average{10, 10, 10, 10, 10, 10};

StagedOptions withRaces(StagedLayout layout = StagedLayout::OneRoom)
{
    StagedOptions options;
    options.layout = layout;
    options.extraFiles = {
        {"classes.json", fixtureFile("characters", "classes.json")},
        {"races.json", fixtureFile("characters", "races.json")},
        {"items.json", fixtureFile("characters", "items.json")}, // the classes' starting gear
    };
    return options;
}

// A goblin sentry (detection radius 6) `distance` squares east of the player, in plain sight.
Game goblinAtDistance(int distance, const std::string& race)
{
    std::string row = "#@" + std::string(12, '.') + "#";
    row[static_cast<std::size_t>(1 + distance)] = 'g';
    Game game = makeStagedGame({
        "###############",
        row,
        "#>............#",
        "###############",
    }, sentryJson("goblin", 'g', 6), withRaces());
    game.createCharacter({average, "fighter", race});
    return game;
}

TEST(KeenSenses, AMonsterSpotsAnElfTwoSquaresCloserThanAnyoneElse)
{
    Game human = goblinAtDistance(6, "human");
    human.advanceTicks(1);
    EXPECT_EQ(human.snapshot().mode, GameMode::Combat);

    Game elfAtSix = goblinAtDistance(6, "elf");
    elfAtSix.advanceTicks(1);
    EXPECT_EQ(elfAtSix.snapshot().mode, GameMode::Exploration);

    Game elfAtFive = goblinAtDistance(5, "elf");
    elfAtFive.advanceTicks(1);
    EXPECT_EQ(elfAtFive.snapshot().mode, GameMode::Exploration);

    Game elfAtFour = goblinAtDistance(4, "elf");
    elfAtFour.advanceTicks(1);
    EXPECT_EQ(elfAtFour.snapshot().mode, GameMode::Combat);
}

// A long corridor (no rooms): reveal works by radius from the player.
Game inCorridor(const std::string& race)
{
    Game game = makeStagedGame({
        "################",
        "#@............>#",
        "################",
    }, sentryJson("goblin", 'g', 6), withRaces(StagedLayout::Corridor));
    game.createCharacter({average, "fighter", race});
    return game;
}

TEST(KeenSenses, AnElfRevealsFiveSquaresAroundItInsteadOfThree)
{
    const Snapshot elf = inCorridor("elf").snapshot();
    EXPECT_TRUE(elf.revealed.isRevealed({6, 1}));  // 5 squares east
    EXPECT_FALSE(elf.revealed.isRevealed({7, 1})); // 6 squares east

    const Snapshot human = inCorridor("human").snapshot();
    EXPECT_TRUE(human.revealed.isRevealed({4, 1}));
    EXPECT_FALSE(human.revealed.isRevealed({5, 1}));
}

TEST(KeenSenses, OtherRacesKeepTheConfiguredRevealRadius)
{
    for (const char* race : {"human", "dwarf", "halfling"}) {
        EXPECT_EQ(inCorridor(race).playerRevealRadius(), 3) << race;
    }
    EXPECT_EQ(inCorridor("elf").playerRevealRadius(), 5);
}

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

// A goblin (detection radius 6, +4 to hit for 1d6+2) right next to a level-1 fighter of `race`
// (STR 10: +2 to hit; AC 18), who has just been spotted, with initiative forced: `playerFirst`
// or the goblin first.
StagedFight spottedByAGoblin(const std::string& race, bool playerFirst)
{
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#>....#",
        "#######",
    }, StagedMonster{"goblin", 'g'}.json(), withRaces());
    fight.game.createCharacter({average, "fighter", race});
    fight.dice.forceD20(playerFirst ? 20 : 1); // your initiative
    fight.dice.forceD20(playerFirst ? 1 : 20); // the goblin's
    if (!playerFirst) {
        fight.dice.forceD20(1); // its first attack: a natural 1 misses
    }
    fight.game.advanceTicks(1);
    return fight;
}

TEST(KeenSenses, AnElfSurprisesAMonsterThatHasNotYetActed)
{
    StagedFight fight = spottedByAGoblin("elf", true);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.dice.forceD20(2); // your attack misses (2 + 2 vs AC 12)
    fight.game.submit(AttackCommand{});
    fight.game.submit(EndTurnCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("You catch the goblin by surprise!"));
    EXPECT_THAT(fight.game.messages(), Contains("The goblin is surprised and loses its turn."));
    EXPECT_EQ(fight.game.snapshot().stats.hp, 10);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(KeenSenses, OtherRacesCannotSurpriseAMonsterThatHasNoticedThem)
{
    StagedFight fight = spottedByAGoblin("human", true);

    fight.dice.forceD20(2);    // your attack misses
    fight.game.submit(AttackCommand{});
    fight.dice.forceD20(15);   // the goblin's attack hits AC 18 (15 + 4)
    fight.dice.forceDie(6, 1); // for 1 + 2
    fight.game.submit(EndTurnCommand{});

    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("surprise"))));
    EXPECT_EQ(fight.game.snapshot().stats.hp, 7); // d10 + CON 11 (+0) = 10, less 3
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(KeenSenses, AMonsterThatHasAlreadyActedIsNotSurprised)
{
    StagedFight fight = spottedByAGoblin("elf", false); // the goblin went first (and missed)

    fight.dice.forceD20(2); // your attack misses
    fight.game.submit(AttackCommand{});
    fight.dice.forceD20(1); // round 2: the goblin attacks again and misses
    fight.game.submit(EndTurnCommand{});

    EXPECT_THAT(fight.game.messages(), Not(Contains(HasSubstr("surprise"))));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

} // namespace
} // namespace dungeon::test

// Elf Keen Senses (races.json trait): reveal radius 5, and +2 detection range. "+2 detection
// range" means the elf notices monsters 2 squares before they notice it: every monster's
// detection radius against a Keen Senses character is 2 smaller, so a monster with radius 6
// must come within 4 squares (line of sight still required) to spot an elf.

#include "Support/StagedGame.h"
#include "Support/TestGame.h"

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

} // namespace
} // namespace dungeon::test

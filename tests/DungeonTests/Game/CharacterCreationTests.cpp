// Character creation as a mode: six 4d6-drop-lowest rolls (every die shown), then a class and a
// race, then confirm. The dice are forced through ScriptedRandom.

#include "Core/ScriptedRandom.h"
#include "Support/TestGame.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <memory>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

// STR 6 5 3 [1] = 14, DEX [2] 6 6 2 = 14, CON 4 4 4 [4] = 12, INT 1 1 1 [1] = 3,
// WIS 6 6 6 [6] = 18, CHA 3 [2] 5 4 = 12. (On a tie the first lowest die is the dropped one.)
constexpr std::array<std::array<int, 4>, 6> forcedDice{{
    {6, 5, 3, 1},
    {2, 6, 6, 2},
    {4, 4, 4, 4},
    {1, 1, 1, 1},
    {6, 6, 6, 6},
    {3, 2, 5, 4},
}};

Game startCreation()
{
    auto dice = std::make_unique<ScriptedRandom>(7);
    for (const auto& ability : forcedDice) {
        for (const int die : ability) {
            dice->forceDie(6, die);
        }
    }
    return Game{std::move(dice), loadContentDirectory(fixtureDirectory("characters")), StartCharacterCreation{}};
}

TEST(CharacterCreation, ARunCanStartInCharacterCreation)
{
    const Snapshot snapshot = startCreation().snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::CharacterCreation);
    ASSERT_TRUE(snapshot.creation.has_value());
    EXPECT_FALSE(snapshot.creation->chosenClass.has_value());
    EXPECT_FALSE(snapshot.creation->chosenRace.has_value());
    EXPECT_FALSE(snapshot.creation->preview.has_value());
}

TEST(CharacterCreation, EachAbilityIsFourD6DropLowestWithEveryDieShown)
{
    const CreationView creation = *startCreation().snapshot().creation;

    const std::array<int, 6> totals{14, 14, 12, 3, 18, 12};
    const std::array<int, 6> dropped{3, 0, 0, 0, 0, 1};
    for (std::size_t i = 0; i < 6; ++i) {
        EXPECT_EQ(creation.rolls[i].dice, forcedDice[i]) << "ability " << i;
        EXPECT_EQ(creation.rolls[i].total, totals[i]) << "ability " << i;
        EXPECT_EQ(creation.rolls[i].dropped, dropped[i]) << "ability " << i;
    }
    EXPECT_EQ(creation.scores.strength, 14);
    EXPECT_EQ(creation.scores.wisdom, 18);
}

TEST(CharacterCreation, ListsTheClassesAndRacesFromTheData)
{
    const CreationView creation = *startCreation().snapshot().creation;
    ASSERT_EQ(creation.classes.size(), 4u);
    EXPECT_EQ(creation.classes[0].id, "fighter");
    EXPECT_EQ(creation.classes[0].name, "Fighter");
    EXPECT_THAT(creation.classes[0].summary, HasSubstr("d10"));
    ASSERT_EQ(creation.races.size(), 4u);
    EXPECT_EQ(creation.races[2].name, "Elf");
    EXPECT_THAT(creation.races[2].summary, HasSubstr("Keen Senses"));
}

TEST(CharacterCreation, ChoosingARaceShowsTheScoresWithItsBonuses)
{
    Game game = startCreation();
    game.submit(ChooseRaceCommand{"elf"});

    const CreationView creation = *game.snapshot().creation;
    EXPECT_EQ(creation.chosenRace, "elf");
    EXPECT_EQ(creation.scores.dexterity, 16);   // 14 + 2
    EXPECT_EQ(creation.scores.intelligence, 4); // 3 + 1
    EXPECT_EQ(creation.scores.strength, 14);
}

TEST(CharacterCreation, ChoosingBothPreviewsTheLevelOneCharacter)
{
    Game game = startCreation();
    game.submit(ChooseClassCommand{"wizard"});
    game.submit(ChooseRaceCommand{"elf"});

    const CreationView creation = *game.snapshot().creation;
    ASSERT_TRUE(creation.preview.has_value());
    EXPECT_EQ(creation.preview->maxHitPoints, 7); // d6 + CON 12 (+1)
    EXPECT_EQ(creation.preview->armourClass, 13); // 10 + DEX 16 (+3)
    EXPECT_EQ(creation.preview->proficiencyBonus, 2);
}

TEST(CharacterCreation, ConfirmingStartsExploringAsTheChosenCharacter)
{
    Game game = startCreation();
    game.submit(ChooseClassCommand{"fighter"}); // changed below
    game.submit(ChooseClassCommand{"wizard"});
    game.submit(ChooseRaceCommand{"elf"});
    game.submit(ConfirmCharacterCommand{});

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::Exploration);
    EXPECT_FALSE(snapshot.creation.has_value());
    EXPECT_EQ(snapshot.stats.className, "Wizard");
    EXPECT_EQ(snapshot.stats.raceName, "Elf");
    EXPECT_EQ(snapshot.stats.maxHp, 7);
    EXPECT_EQ(snapshot.stats.armourClass, 13);
    EXPECT_EQ(snapshot.stats.abilities.dexterity, 16);
    EXPECT_EQ(game.playerRevealRadius(), 5);
    EXPECT_THAT(game.messages(), Contains(HasSubstr("You are an Elf Wizard.")));
}

TEST(CharacterCreation, ConfirmingNeedsAClassAndARace)
{
    Game game = startCreation();
    game.submit(ChooseClassCommand{"wizard"});
    game.submit(ConfirmCharacterCommand{});

    EXPECT_EQ(game.snapshot().mode, GameMode::CharacterCreation);
    EXPECT_THAT(game.messages(), Contains(HasSubstr("Choose a class and a race first.")));
}

TEST(CharacterCreation, AnUnknownChoiceIsRefused)
{
    Game game = startCreation();
    game.submit(ChooseClassCommand{"bard"});
    game.submit(ChooseRaceCommand{"gnome"});

    const CreationView creation = *game.snapshot().creation;
    EXPECT_FALSE(creation.chosenClass.has_value());
    EXPECT_FALSE(creation.chosenRace.has_value());
}

TEST(CharacterCreation, TheGameWaitsUntilTheCharacterIsDone)
{
    Game game = startCreation();
    const Position start = game.snapshot().playerPosition;

    game.submit(MoveCommand{Direction::East});
    game.submit(PauseCommand{});
    game.advanceTicks(50);

    const Snapshot snapshot = game.snapshot();
    EXPECT_EQ(snapshot.mode, GameMode::CharacterCreation);
    EXPECT_EQ(snapshot.playerPosition, start);
    EXPECT_EQ(snapshot.tick, 0u);
    EXPECT_FALSE(snapshot.paused);
}

TEST(CharacterCreation, CreationCommandsDoNothingOnceExploring)
{
    Game game = makeGameWithCharacter({{10, 10, 10, 10, 10, 10}, "fighter", "dwarf"});
    game.submit(ChooseClassCommand{"wizard"});
    game.submit(ConfirmCharacterCommand{});

    EXPECT_EQ(game.snapshot().stats.className, "Fighter");
    EXPECT_FALSE(game.snapshot().creation.has_value());
}

TEST(CharacterCreation, NeedsClassesAndRaces)
{
    EXPECT_THROW(
        (Game{std::make_unique<SeededRandom>(1), loadContentDirectory(fixtureDirectory("minimal")), StartCharacterCreation{}}),
        std::invalid_argument);
}

} // namespace
} // namespace dungeon::test

// XP and levelling through the facade: kills give XP by challenge rating (levelling.json), the
// 5e thresholds trigger level-ups with HP, proficiency, hit dice and ability score improvements,
// and levels past the table give the smaller fixed rewards from config.json.

#include "Support/CombatTestSupport.h"
#include "Support/ItemTestSupport.h"
#include "Support/StagedGame.h"
#include "Support/TestData.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

// The player starts next to a monster marked 'g'.
const std::vector<std::string> arena{
    "######",
    "#@g..#",
    "#...>#",
    "######",
};
constexpr Position preySquare{2, 1};

// A 1 HP monster of the given CR that never notices the player on its own.
std::string preyJson(const std::string& cr)
{
    StagedMonster prey{"prey", 'g'};
    prey.hitPoints = 1;
    prey.detectionRadius = 0;
    prey.cr = cr;
    return prey.json();
}

// The levelling fixture (5e thresholds) plus `extraConfig` sections for config.json.
StagedOptions levellingOptions(const std::string& extraConfig = {})
{
    StagedOptions options;
    options.extraFiles = {{"levelling.json", fixtureFile("levelling", "levelling.json")}};
    options.extraConfig = extraConfig;
    return options;
}

// A fight with the test hero next to a 1 HP prey of challenge rating `cr`.
StagedFight preyFight(const std::string& cr, const std::string& extraConfig = {})
{
    StagedFight fight = makeStagedFight(arena, preyJson(cr), levellingOptions(extraConfig));
    fight.game.setPlayerCharacter(testHero());
    return fight;
}

// Attacks the monster next to the player from exploration and kills it: you win initiative
// (20 vs 1) and roll a natural 20.
void killAdjacent(StagedFight& fight)
{
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.dice.forceD20(20);
    fight.game.submit(AttackCommand{});
}

bool logContains(const Game& game, const std::string& text)
{
    const std::vector<std::string>& lines = game.messages();
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
}

TEST(Levelling, KillingAMonsterAwardsXpForItsChallengeRating)
{
    StagedFight fight = preyFight("1/4");
    killAdjacent(fight);

    EXPECT_EQ(fight.game.snapshot().stats.xp, 50);
    EXPECT_TRUE(logContains(fight.game, "You gain 50 XP."));
}

TEST(Levelling, ThreeHundredXpReachesLevelTwoWithTheAverageHitDiePlusCon)
{
    StagedFight fight = preyFight("1/4");
    fight.game.gainExperience(299);
    EXPECT_EQ(fight.game.snapshot().stats.level, 1);

    fight.game.gainExperience(1);

    const PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.level, 2);
    // d10 average (5 + 1) + CON 14 (+2) = 8 more: 20 -> 28, and current HP rises with it.
    EXPECT_EQ(stats.maxHp, 28);
    EXPECT_EQ(stats.hp, 28);
    EXPECT_EQ(stats.xpToNextLevel, 600); // level 3 at 900
    EXPECT_EQ(stats.hitDice, 2);
    EXPECT_EQ(stats.hitDiceMax, 2);
    EXPECT_TRUE(logContains(fight.game, "You reach level 2"));
    EXPECT_TRUE(logContains(fight.game, "+8 max HP (6 + 2 CON)"));
}

TEST(Levelling, KillsAddUpAndTheKillThatCrossesAThresholdLevelsYouUp)
{
    StagedFight fight = preyFight("1"); // CR 1: 200 XP
    killAdjacent(fight);
    EXPECT_EQ(fight.game.snapshot().stats.level, 1);

    fight.game.placeMonster("prey", preySquare);
    killAdjacent(fight);

    const PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.xp, 400);
    EXPECT_EQ(stats.level, 2);
    EXPECT_EQ(stats.xpToNextLevel, 500);
    EXPECT_TRUE(logContains(fight.game, "You reach level 2!"));
}

TEST(Levelling, AMonsterWithoutAChallengeRatingCountsAsCrOneEighth)
{
    StagedFight fight = makeStagedFight(arena, StagedMonster{"prey", 'g', 0, 3'600'000, 1}.json(), levellingOptions());
    fight.game.setPlayerCharacter(testHero());
    killAdjacent(fight);

    EXPECT_EQ(fight.game.snapshot().stats.xp, 25);
}

TEST(Levelling, ABigAwardGainsEveryLevelItCrossesEachWithItsOwnMessage)
{
    StagedFight fight = preyFight("1/4");
    fight.game.gainExperience(6500); // level 5

    const PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.level, 5);
    EXPECT_EQ(stats.maxHp, 20 + 4 * 8);
    EXPECT_EQ(stats.hitDiceMax, 5);
    EXPECT_EQ(stats.xpToNextLevel, 14000 - 6500);
    for (const char* line : {"You reach level 2!", "You reach level 3!", "You reach level 4!", "You reach level 5!"}) {
        EXPECT_TRUE(logContains(fight.game, line)) << line;
    }
}

TEST(Levelling, ProficiencyBonusRisesAtFiveNineThirteenAndSeventeen)
{
    StagedFight fight = preyFight("1/4");
    const auto proficiencyAt = [&](int xp) {
        fight.game.gainExperience(xp - fight.game.snapshot().stats.xp);
        return fight.game.snapshot().stats.proficiencyBonus;
    };
    EXPECT_EQ(proficiencyAt(2700), 2);   // level 4
    EXPECT_EQ(proficiencyAt(6500), 3);   // level 5
    EXPECT_TRUE(logContains(fight.game, "proficiency bonus +3"));
    EXPECT_EQ(proficiencyAt(34000), 3);  // level 8
    EXPECT_EQ(proficiencyAt(48000), 4);  // level 9
    EXPECT_EQ(proficiencyAt(100000), 4); // level 12
    EXPECT_EQ(proficiencyAt(120000), 5); // level 13
    EXPECT_EQ(proficiencyAt(195000), 5); // level 16
    EXPECT_EQ(proficiencyAt(225000), 6); // level 17
    EXPECT_EQ(proficiencyAt(355000), 6); // level 20
    EXPECT_EQ(fight.game.snapshot().stats.level, 20);
}

TEST(Levelling, AbilityScoreImprovementsComeAtFourEightTwelveSixteenAndNineteen)
{
    StagedFight fight = preyFight("1/4");
    const auto pendingAt = [&](int xp) {
        fight.game.gainExperience(xp - fight.game.snapshot().stats.xp);
        return fight.game.snapshot().stats.pendingAbilityImprovements;
    };
    EXPECT_EQ(pendingAt(900), 0);    // level 3
    EXPECT_EQ(pendingAt(2700), 1);   // level 4
    EXPECT_TRUE(logContains(fight.game, "an ability score improvement to choose"));
    EXPECT_EQ(pendingAt(23000), 1);  // level 7
    EXPECT_EQ(pendingAt(34000), 2);  // level 8
    EXPECT_EQ(pendingAt(100000), 3); // level 12
    EXPECT_EQ(pendingAt(195000), 4); // level 16
    EXPECT_EQ(pendingAt(265000), 4); // level 18
    EXPECT_EQ(pendingAt(305000), 5); // level 19
    EXPECT_EQ(pendingAt(355000), 5); // level 20
    EXPECT_EQ(fight.game.snapshot().stats.pendingAbilityPoints, 2);
}

TEST(Levelling, AnImprovementCanGiveTwoToOneAbility)
{
    StagedFight fight = preyFight("1/4");
    fight.game.gainExperience(2700); // level 4

    fight.game.submit(ImproveAbilitiesCommand{Ability::Strength, std::nullopt});

    const PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.abilities.strength, 18);
    EXPECT_EQ(stats.pendingAbilityImprovements, 0);
    EXPECT_EQ(stats.pendingAbilityPoints, 0);
    EXPECT_TRUE(logContains(fight.game, "STR 16 -> 18"));
}

TEST(Levelling, AnImprovementCanGiveOneEachToTwoAbilities)
{
    StagedFight fight = preyFight("1/4");
    fight.game.gainExperience(2700);

    fight.game.submit(ImproveAbilitiesCommand{Ability::Dexterity, Ability::Wisdom});

    const PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.abilities.dexterity, 11);
    EXPECT_EQ(stats.abilities.wisdom, 11);
    EXPECT_EQ(stats.abilities.strength, 16);
}

TEST(Levelling, AnImprovementCantRaiseAScoreAboveTwenty)
{
    StagedFight fight = preyFight("1/4");
    PlayerCharacter hero = testHero();
    hero.abilities.strength = 19;
    fight.game.setPlayerCharacter(hero);
    fight.game.gainExperience(2700);

    fight.game.submit(ImproveAbilitiesCommand{Ability::Strength, std::nullopt});

    EXPECT_EQ(fight.game.snapshot().stats.abilities.strength, 19);
    EXPECT_EQ(fight.game.snapshot().stats.pendingAbilityImprovements, 1); // still there to spend
    EXPECT_TRUE(logContains(fight.game, "STR can't go above 20."));

    fight.game.submit(ImproveAbilitiesCommand{Ability::Strength, Ability::Constitution});
    EXPECT_EQ(fight.game.snapshot().stats.abilities.strength, 20);
}

TEST(Levelling, WithNoImprovementPendingTheCommandIsRefused)
{
    StagedFight fight = preyFight("1/4");
    fight.game.submit(ImproveAbilitiesCommand{Ability::Strength, std::nullopt});

    EXPECT_EQ(fight.game.snapshot().stats.abilities.strength, 16);
    EXPECT_TRUE(logContains(fight.game, "You have no ability score improvement to make."));
}

TEST(Levelling, AHigherConModifierAddsHitPointsForEveryLevel)
{
    StagedFight fight = preyFight("1/4");
    fight.game.gainExperience(2700); // level 4: 20 + 3 * 8 = 44 HP
    ASSERT_EQ(fight.game.snapshot().stats.maxHp, 44);

    fight.game.submit(ImproveAbilitiesCommand{Ability::Constitution, std::nullopt}); // CON 14 -> 16: +1 mod

    EXPECT_EQ(fight.game.snapshot().stats.maxHp, 48);
    EXPECT_EQ(fight.game.snapshot().stats.hp, 48);
}

TEST(Levelling, TheImprovementCanWaitAndBeMadeInCombat)
{
    StagedFight fight = preyFight("1/4");
    fight.game.gainExperience(2700);
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.dice.forceD20(1); // a natural 1: the prey survives, the fight goes on
    fight.game.submit(AttackCommand{});
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.game.submit(ImproveAbilitiesCommand{Ability::Strength, std::nullopt});

    EXPECT_EQ(fight.game.snapshot().stats.abilities.strength, 18);
    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    ASSERT_TRUE(fight.game.snapshot().combat);
    // Free: still your turn, with all your movement.
    EXPECT_EQ(fight.game.snapshot().combat->activeId, playerCombatant);
    EXPECT_EQ(fight.game.snapshot().combat->movementLeft, 6);
}

// Past level 20 (the defaults: 50000 XP a level, +5 HP, +1 to an ability every 2 levels).

TEST(Levelling, PastTwentyEachLevelCostsAFixedAmountAndGivesFlatHitPoints)
{
    StagedFight fight = preyFight("1/4");
    fight.game.gainExperience(355000); // level 20
    const PlayerStats atTwenty = fight.game.snapshot().stats;
    ASSERT_EQ(atTwenty.level, 20);
    EXPECT_EQ(atTwenty.xpToNextLevel, 50000);

    fight.game.gainExperience(50000);

    const PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.level, 21);
    EXPECT_EQ(stats.maxHp, atTwenty.maxHp + 5); // no hit die, no CON
    EXPECT_EQ(stats.proficiencyBonus, 6);       // bounded accuracy: stays at the level-20 bonus
    EXPECT_EQ(stats.pendingAbilityImprovements, atTwenty.pendingAbilityImprovements);
    EXPECT_EQ(stats.hitDiceMax, 21);
    EXPECT_EQ(stats.xpToNextLevel, 50000);
    EXPECT_TRUE(logContains(fight.game, "You reach level 21! +5 max HP, a d10 hit die."));
}

TEST(Levelling, PastTwentyEveryOtherLevelGivesPlusOneToAnAbility)
{
    StagedFight fight = preyFight("1/4");
    PlayerCharacter hero = testHero();
    fight.game.setPlayerCharacter(hero);
    fight.game.gainExperience(355000);
    const int pendingAtTwenty = fight.game.snapshot().stats.pendingAbilityImprovements;
    // Spend the five 5e improvements first.
    for (int i = 0; i < pendingAtTwenty; ++i) {
        fight.game.submit(ImproveAbilitiesCommand{Ability::Intelligence, Ability::Charisma});
    }
    ASSERT_EQ(fight.game.snapshot().stats.pendingAbilityImprovements, 0);

    fight.game.gainExperience(100000); // levels 21 and 22

    PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.level, 22);
    EXPECT_EQ(stats.pendingAbilityImprovements, 1);
    EXPECT_EQ(stats.pendingAbilityPoints, 1);
    EXPECT_TRUE(logContains(fight.game, "You reach level 22! +5 max HP, a d10 hit die, +1 to an ability of your choice."));

    fight.game.submit(ImproveAbilitiesCommand{Ability::Strength, Ability::Dexterity}); // two abilities: refused
    EXPECT_TRUE(logContains(fight.game, "This improvement raises one ability by 1."));
    fight.game.submit(ImproveAbilitiesCommand{Ability::Strength, std::nullopt});

    stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.abilities.strength, 17);
    EXPECT_EQ(stats.pendingAbilityImprovements, 0);
}

TEST(Levelling, ThePastTwentyRewardsAreTunableInConfig)
{
    StagedFight fight = preyFight("1/4", R"("levelling": { "pastTable": {
        "experiencePerLevel": 1000, "hitPointsPerLevel": 2, "abilityIncreaseEveryLevels": 3 } })");
    fight.game.gainExperience(355000);
    const int maxHpAtTwenty = fight.game.snapshot().stats.maxHp;
    const int pendingAtTwenty = fight.game.snapshot().stats.pendingAbilityImprovements;

    fight.game.gainExperience(3000); // levels 21, 22, 23

    const PlayerStats stats = fight.game.snapshot().stats;
    EXPECT_EQ(stats.level, 23);
    EXPECT_EQ(stats.maxHp, maxHpAtTwenty + 3 * 2);
    EXPECT_EQ(stats.pendingAbilityImprovements, pendingAtTwenty + 1); // at 23 only
    EXPECT_EQ(stats.xpToNextLevel, 1000);
}

TEST(Levelling, HitPointsCanBeRolledInsteadOfTheAverage)
{
    StagedFight fight = preyFight("1/4", R"("levelling": { "hitPoints": "roll" })");
    fight.dice.forceDie(10, 3);

    fight.game.gainExperience(300);

    EXPECT_EQ(fight.game.snapshot().stats.maxHp, 20 + 3 + 2);
    EXPECT_TRUE(logContains(fight.game, "+5 max HP (rolled 3 + 2 CON)"));
}

TEST(Levelling, ALevelAlwaysGivesAtLeastOneHitPoint)
{
    StagedFight fight = preyFight("1/4");
    PlayerCharacter frail = testHero();
    frail.hitDie = 6;
    frail.abilities.constitution = 1; // -5: 4 - 5 = -1, so 1
    fight.game.setPlayerCharacter(frail);

    fight.game.gainExperience(300);

    EXPECT_EQ(fight.game.snapshot().stats.maxHp, 21);
}

TEST(Levelling, WithoutLevellingDataKillsGiveNoLevels)
{
    StagedFight fight = makeStagedFight(arena, preyJson("1"));
    fight.game.setPlayerCharacter(testHero());
    killAdjacent(fight);
    fight.game.gainExperience(1'000'000);

    EXPECT_EQ(fight.game.snapshot().stats.level, 1);
    EXPECT_EQ(fight.game.snapshot().stats.xpToNextLevel, 0);
}

TEST(Levelling, HitDiceAreTrackedOnePerLevel)
{
    StagedFight fight = preyFight("1/4");
    PlayerCharacter hero = testHero();
    hero.hitDiceSpent = 1; // a short rest spent one
    fight.game.setPlayerCharacter(hero);
    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 0);

    fight.game.gainExperience(900); // level 3

    EXPECT_EQ(fight.game.snapshot().stats.hitDice, 2);
    EXPECT_EQ(fight.game.snapshot().stats.hitDiceMax, 3);
    EXPECT_EQ(fight.game.playerCharacter().hitDiceAvailable(), 2);
}

// Class features come from the class data, by level.

TEST(Levelling, ClassFeaturesUnlockAtTheLevelsTheClassDataGives)
{
    StagedOptions options = levellingOptions();
    options.extraFiles.emplace("classes.json", fixtureFile("levelling", "classes.json"));
    options.extraFiles.emplace("races.json", fixtureFile("characters", "races.json"));
    options.extraFiles.emplace("items.json", fixtureFile("characters", "items.json"));
    StagedFight fight = makeStagedFight(arena, preyJson("1/4"), options);
    fight.game.createCharacter({AbilityScores{15, 12, 14, 10, 13, 8}, "fighter", "human"});
    EXPECT_TRUE(fight.game.playerCharacter().hasFeature("second_wind"));
    EXPECT_FALSE(fight.game.playerCharacter().hasFeature("action_surge"));

    fight.game.gainExperience(300);

    EXPECT_TRUE(fight.game.playerCharacter().hasFeature("action_surge"));
    EXPECT_EQ(fight.game.snapshot().stats.features, (std::vector<std::string>{"Second Wind", "Action Surge"}));
    EXPECT_TRUE(logContains(fight.game, "You reach level 2!"));
    EXPECT_TRUE(logContains(fight.game, ", Action Surge."));
}

// AC is cached on the character; an improvement that raises DEX must refresh it.

// The prey fight with a light and a heavy armour in items.json; the hero (DEX 10) wears `armourId`
// and is at level 4 with one improvement to spend.
StagedFight armouredPreyFight(const std::string& armourId)
{
    StagedOptions options = levellingOptions();
    options.extraFiles.emplace("items.json", itemsFile(R"j(
        { "id": "leather", "name": "Leather Armour", "glyph": "[", "kind": "armour",
          "armour": { "category": "light", "baseArmourClass": 11 } },
        { "id": "chain", "name": "Chain Mail", "glyph": "[", "kind": "armour",
          "armour": { "category": "heavy", "baseArmourClass": 16 } })j"));
    StagedFight fight = makeStagedFight(arena, preyJson("1/4"), options);
    fight.game.setPlayerCharacter(testHero());
    EXPECT_TRUE(fight.game.giveItem(armourId, 1));
    fight.game.submit(EquipCommand{0});
    fight.game.gainExperience(2700); // level 4
    return fight;
}

TEST(Levelling, RaisingDexterityInLightArmourRaisesArmourClass)
{
    StagedFight fight = armouredPreyFight("leather");
    ASSERT_EQ(fight.game.snapshot().stats.armourClass, 11); // 11 + DEX 10 (+0)

    fight.game.submit(ImproveAbilitiesCommand{Ability::Dexterity, std::nullopt}); // DEX 12 (+1)

    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 12);
    EXPECT_EQ(fight.game.playerCharacter().armourClass, 12);
}

TEST(Levelling, RaisingDexterityInHeavyArmourLeavesArmourClassAlone)
{
    StagedFight fight = armouredPreyFight("chain");
    ASSERT_EQ(fight.game.snapshot().stats.armourClass, 16);

    fight.game.submit(ImproveAbilitiesCommand{Ability::Dexterity, std::nullopt});

    EXPECT_EQ(fight.game.snapshot().stats.abilities.dexterity, 12);
    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 16);
}

} // namespace
} // namespace dungeon::test

// Fighter class features (5e), through the facade: Fighting Style (a level-1 choice), Extra
// Attack (level 5, more attacks at 11 and 20), Second Wind and Action Surge.

#include "Support/ItemTestSupport.h"
#include "Support/TestData.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <utility>
#include <optional>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;

std::string fighterItems()
{
    return itemsFile(R"j(
        { "id": "longsword", "name": "Longsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d8", "versatile": "1d10" } },
        { "id": "shortsword", "name": "Shortsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["finesse", "light"] } },
        { "id": "greatsword", "name": "Greatsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "2d6", "properties": ["heavy", "twoHanded"] } },
        { "id": "shortbow", "name": "Shortbow", "glyph": "}", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["twoHanded"], "ranged": { "range": 80, "ammo": "arrow" } } },
        { "id": "arrow", "name": "Arrow", "glyph": "/", "kind": "misc", "stackable": true },
        { "id": "chain", "name": "Chain Mail", "glyph": "[", "kind": "armour",
          "armour": { "category": "heavy", "baseArmourClass": 16 } },
        { "id": "shield", "name": "Shield", "glyph": "[", "kind": "shield",
          "armour": { "category": "shield", "armourClassBonus": 2 } },
        )j" + healingPotionJson());
}

// A fighter of `level` with STR 16 (+3), DEX 10, proficiency +2 (+3 from level 5), 30 HP, no
// natural armour and plain fists, holding the fighter features 5e gives by that level.
PlayerCharacter fighter(int level = 1)
{
    PlayerCharacter hero = testHero();
    hero.unarmouredArmourClass = 10;
    hero.unarmed = Weapon{};
    hero.className = "Fighter";
    hero.classId = "fighter";
    hero.level = level;
    hero.proficiencyBonus = level >= 5 ? 3 : 2;
    hero.maxHitPoints = 30;
    hero.hitPoints = 30;
    hero.features.push_back({1, "fighting_style", "Fighting Style"});
    hero.features.push_back({1, "second_wind", "Second Wind"});
    if (level >= 2) {
        hero.features.push_back({2, "action_surge", "Action Surge"});
    }
    if (level >= 5) {
        hero.features.push_back({5, "extra_attack", "Extra Attack"});
    }
    return hero;
}

// A goblin (AC 12, `goblinHp` HP) right next to you, with room to spare.
StagedFight fighterFight(int level = 1, int goblinHp = 40, int gap = 0)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = goblinHp;
    std::string row = "#@" + std::string(static_cast<std::size_t>(gap), '.') + "g...#";
    StagedFight fight = makeStagedFight({
        std::string(row.size(), '#'),
        row,
        "#>" + std::string(row.size() - 3, '.') + "#",
        std::string(row.size(), '#'),
    }, goblin.json(), withItems(fighterItems()));
    fight.game.setPlayerCharacter(fighter(level));
    return fight;
}

int slotOf(const Game& game, const std::string& name)
{
    const std::vector<InventorySlotView> pack = game.snapshot().inventory;
    for (std::size_t i = 0; i < pack.size(); ++i) {
        if (pack[i].name == name) {
            return static_cast<int>(i);
        }
    }
    ADD_FAILURE() << name << " is not in the pack";
    return -1;
}

void giveAndEquip(Game& game, const std::string& id, const std::string& name)
{
    ASSERT_TRUE(game.giveItem(id));
    game.submit(EquipCommand{slotOf(game, name), std::nullopt});
}

// Combat starts with you first (you roll 20, the goblin 1).
void startFight(StagedFight& fight)
{
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);
}

int goblinHitPoints(const Game& game)
{
    return game.snapshot().monsters.at(0).hitPoints;
}

bool logHas(const Game& game, const std::string& text)
{
    const std::vector<std::string>& lines = game.messages();
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
}

int linesContaining(const Game& game, const std::string& text)
{
    const std::vector<std::string>& lines = game.messages();
    return static_cast<int>(std::count_if(
        lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; }));
}

// A floor with no monsters on it (so resting is allowed), and the fighter at `level` on it with
// `hitPoints` HP of 30.
StagedFight quietFight(int level, int hitPoints = 30, StagedOptions options = withItems(fighterItems()))
{
    StagedMonster goblin{"goblin", 'g'};
    StagedFight fight = makeStagedFight({
        "######",
        "#@...#",
        "#...>#",
        "######",
    }, goblin.json(), std::move(options));
    PlayerCharacter hero = fighter(level);
    hero.hitPoints = hitPoints;
    fight.game.setPlayerCharacter(hero);
    return fight;
}

// The stats panel's resource called `name`, if it shows one.
std::optional<LimitedResource> resourceShown(const Game& game, const std::string& name)
{
    for (const LimitedResource& resource : game.snapshot().stats.resources) {
        if (resource.name == name) {
            return resource;
        }
    }
    return std::nullopt;
}

int usesShown(const Game& game, const std::string& name)
{
    const std::optional<LimitedResource> resource = resourceShown(game, name);
    return resource ? resource->uses : -1;
}

int hitPoints(const Game& game)
{
    return game.snapshot().stats.hp;
}

// --- Fighting Style ----------------------------------------------------------------------------

TEST(FightingStyle, DefenseAddsOneToArmourClassWhileWearingArmour)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"defense"});
    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 10); // no armour: no bonus

    giveAndEquip(fight.game, "chain", "Chain Mail");

    EXPECT_EQ(fight.game.snapshot().stats.armourClass, 17); // chain mail 16 + 1
    EXPECT_THAT(fight.game.messages(), Contains("You adopt the Defense fighting style."));
}

TEST(FightingStyle, TheStatsPanelShowsThatAStyleIsWaitingThenWhichOneWasChosen)
{
    StagedFight fight = fighterFight();
    EXPECT_TRUE(fight.game.snapshot().stats.choosingFightingStyle);
    EXPECT_EQ(fight.game.snapshot().stats.fightingStyle, "");

    fight.game.submit(ChooseFightingStyleCommand{"dueling"});

    EXPECT_FALSE(fight.game.snapshot().stats.choosingFightingStyle);
    EXPECT_EQ(fight.game.snapshot().stats.fightingStyle, "Dueling");
    EXPECT_THAT(fight.game.snapshot().stats.features, Contains("Fighting Style: Dueling"));
}

TEST(FightingStyle, TheChoiceIsPermanent)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"dueling"});
    fight.game.submit(ChooseFightingStyleCommand{"defense"});

    EXPECT_EQ(fight.game.snapshot().stats.fightingStyle, "Dueling");
    EXPECT_THAT(fight.game.messages(), Contains("You have already chosen the Dueling fighting style."));
}

TEST(FightingStyle, OnlyCharactersWithTheFeatureCanChooseOne)
{
    StagedFight fight = fighterFight();
    fight.game.setPlayerCharacter(testHero()); // no class features

    fight.game.submit(ChooseFightingStyleCommand{"defense"});

    EXPECT_FALSE(fight.game.snapshot().stats.choosingFightingStyle);
    EXPECT_EQ(fight.game.snapshot().stats.fightingStyle, "");
    EXPECT_THAT(fight.game.messages(), Contains("You have no fighting style to choose."));
}

TEST(FightingStyle, AnUnknownStyleIsRefused)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"protection"});

    EXPECT_TRUE(fight.game.snapshot().stats.choosingFightingStyle);
    EXPECT_THAT(fight.game.messages(), Contains("There is no fighting style called \"protection\"."));
}

TEST(FightingStyle, DuelingAddsTwoDamageWithAOneHandedMeleeWeapon)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"dueling"});
    giveAndEquip(fight.game, "longsword", "Longsword");
    giveAndEquip(fight.game, "shield", "Shield"); // one hand on the sword: 1d8, not the versatile 1d10
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 9); // 4 + STR 3 + Dueling 2
    EXPECT_TRUE(logHas(fight.game, "hit for 9 (1d8+5: 4 + 5)."));
}

TEST(FightingStyle, DuelingDoesNotApplyToAWeaponHeldInTwoHands)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"dueling"});
    giveAndEquip(fight.game, "greatsword", "Greatsword");
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(6, 4);
    fight.dice.forceDie(6, 4);
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 11); // 4 + 4 + STR 3
}

TEST(FightingStyle, ArcheryAddsTwoToHitWithRangedWeapons)
{
    StagedFight fight = fighterFight(1, 40, 2);
    fight.game.submit(ChooseFightingStyleCommand{"archery"});
    giveAndEquip(fight.game, "shortbow", "Shortbow");
    ASSERT_TRUE(fight.game.giveItem("arrow", 5));
    startFight(fight);

    fight.dice.forceD20(8);
    fight.dice.forceDie(6, 3);
    fight.game.submit(AttackCommand{});

    // d20 8 + DEX 0 + proficiency 2 + Archery 2 = 12 vs AC 12: a hit that would miss without it.
    EXPECT_TRUE(logHas(fight.game, "You shoot the goblin with your Shortbow: 8 + 4 = 12 vs AC 12, hit"));
}

TEST(FightingStyle, ArcheryDoesNotHelpMeleeAttacks)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"archery"});
    startFight(fight);

    fight.dice.forceD20(5);
    fight.game.submit(AttackCommand{});

    EXPECT_TRUE(logHas(fight.game, "You attack the goblin: 5 + 5 = 10 vs AC 12, miss."));
}

TEST(FightingStyle, GreatWeaponFightingRerollsOnesAndTwosOnDamageWithATwoHandedWeapon)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"great_weapon"});
    giveAndEquip(fight.game, "greatsword", "Greatsword");
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(6, 1); // rerolled...
    fight.dice.forceDie(6, 4);
    fight.dice.forceDie(6, 2); // ...into a 2, which stands (one reroll per die)
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 9); // 2 + 4 + STR 3
    EXPECT_TRUE(logHas(fight.game, "Great Weapon Fighting: you reroll a 1."));
    EXPECT_TRUE(logHas(fight.game, "hit for 9 (2d6+3: 2 + 4 + 3)."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(FightingStyle, GreatWeaponFightingWorksWithAVersatileWeaponInBothHands)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"great_weapon"});
    giveAndEquip(fight.game, "longsword", "Longsword"); // off hand empty: 1d10
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(10, 2);
    fight.dice.forceDie(10, 7);
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 10); // 7 + STR 3
}

TEST(FightingStyle, GreatWeaponFightingDoesNotApplyToAOneHandedWeapon)
{
    StagedFight fight = fighterFight();
    fight.game.submit(ChooseFightingStyleCommand{"great_weapon"});
    giveAndEquip(fight.game, "longsword", "Longsword");
    giveAndEquip(fight.game, "shield", "Shield");
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 1);
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 4); // 1 + STR 3, kept
    EXPECT_FALSE(logHas(fight.game, "you reroll"));
}

// --- Extra Attack ------------------------------------------------------------------------------

TEST(ExtraAttack, AtLevelFiveTheAttackActionMakesTwoAttacks)
{
    StagedFight fight = fighterFight(5);
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(4, 2);
    fight.dice.forceD20(3); // the second attack misses
    fight.game.submit(AttackCommand{});

    // d20 + STR 3 + proficiency 3; fists 1d4 + 3.
    EXPECT_TRUE(logHas(fight.game, "You attack the goblin: 15 + 6 = 21 vs AC 12, hit for 5 (1d4+3: 2 + 3)."));
    EXPECT_TRUE(logHas(fight.game, "You attack the goblin: 3 + 6 = 9 vs AC 12, miss."));
    EXPECT_EQ(linesContaining(fight.game, "You attack the goblin"), 2);
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 5);
    EXPECT_FALSE(fight.game.snapshot().combat->actionAvailable);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(ExtraAttack, AppliesToAttacksMadeThroughTargeting)
{
    StagedFight fight = fighterFight(5);
    fight.game.submit(ChooseFightingStyleCommand{"dueling"});
    giveAndEquip(fight.game, "longsword", "Longsword");
    giveAndEquip(fight.game, "shield", "Shield");
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(TargetAttackCommand{}); // one target in reach: attacks straight away
    fight.game.submit(ConfirmTargetCommand{}); // in case targeting opened

    EXPECT_EQ(linesContaining(fight.game, "You attack the goblin"), 2);
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 9 - 9); // each hit: 4 + STR 3 + Dueling 2
}

TEST(ExtraAttack, BeforeLevelFiveTheAttackActionIsOneAttack)
{
    StagedFight fight = fighterFight(4);
    startFight(fight);

    fight.dice.forceD20(15);
    fight.game.submit(AttackCommand{});
    fight.game.submit(AttackCommand{}); // the action is spent

    EXPECT_EQ(linesContaining(fight.game, "You attack the goblin"), 1);
    EXPECT_THAT(fight.game.messages(), Contains("You have already used your action this turn."));
}

TEST(ExtraAttack, ScalesToThreeAttacksAtLevelElevenAndFourAtLevelTwenty)
{
    StagedFight eleventh = fighterFight(11);
    startFight(eleventh);
    eleventh.game.submit(AttackCommand{});
    EXPECT_EQ(linesContaining(eleventh.game, "You attack the goblin"), 3);

    StagedFight twentieth = fighterFight(20);
    startFight(twentieth);
    twentieth.game.submit(AttackCommand{});
    EXPECT_EQ(linesContaining(twentieth.game, "You attack the goblin"), 4);
}

TEST(ExtraAttack, AnAttackLeftAfterAKillGoesToAnotherMonsterInReach)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.hitPoints = 3;
    StagedMonster orc{"orc", 'o'};
    orc.hitPoints = 30;
    StagedFight fight = makeStagedFight({
        "#######",
        "#@g...#",
        "#o...>#",
        "#######",
    }, goblin.json() + ", " + orc.json(), withItems(fighterItems()));
    fight.game.setPlayerCharacter(fighter(5));
    fight.dice.forceD20(20); // initiative: you, then the goblin and the orc
    fight.dice.forceD20(1);
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    const int goblinId = fight.game.snapshot().monsters.at(0).id;

    fight.dice.forceD20(15);
    fight.dice.forceDie(4, 1); // 4 damage kills the goblin
    fight.dice.forceD20(15);
    fight.dice.forceDie(4, 2);
    fight.game.submit(AttackCommand{goblinId});

    EXPECT_THAT(fight.game.messages(), Contains("The goblin dies."));
    EXPECT_TRUE(logHas(fight.game, "You attack the orc: 15 + 6 = 21 vs AC 12, hit for 5"));
    ASSERT_EQ(fight.game.snapshot().monsters.size(), 1u);
    EXPECT_EQ(fight.game.snapshot().monsters.at(0).hitPoints, 25);
}

TEST(ExtraAttack, AnAttackLeftWithNothingInReachIsLost)
{
    StagedFight fight = fighterFight(5, 3);
    startFight(fight);

    fight.dice.forceD20(15);
    fight.dice.forceDie(4, 1);
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("The goblin dies."));
    EXPECT_EQ(linesContaining(fight.game, "You attack"), 1);
    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Exploration);
}

TEST(ExtraAttack, EveryShotUsesAPieceOfAmmunition)
{
    StagedFight fight = fighterFight(5, 40, 2);
    giveAndEquip(fight.game, "shortbow", "Shortbow");
    ASSERT_TRUE(fight.game.giveItem("arrow", 1));
    startFight(fight);

    fight.game.submit(AttackCommand{});

    EXPECT_EQ(linesContaining(fight.game, "You shoot the goblin"), 1);
    EXPECT_THAT(fight.game.messages(), Contains("You have no Arrow left for your Shortbow."));
    EXPECT_EQ(slotNamed(fight.game.snapshot(), "Arrow"), nullptr);
}

// --- Second Wind -------------------------------------------------------------------------------

TEST(SecondWind, OnYourTurnABonusActionHealsOneD10PlusFighterLevel)
{
    StagedFight fight = fighterFight(3);
    PlayerCharacter hero = fight.game.playerCharacter();
    hero.hitPoints = 10;
    fight.game.setPlayerCharacter(hero);
    startFight(fight);

    fight.dice.forceDie(10, 6);
    fight.game.submit(SecondWindCommand{});

    EXPECT_EQ(hitPoints(fight.game), 10 + 9);
    EXPECT_THAT(fight.game.messages(), Contains("Second Wind: you regain 9 HP (1d10+3: 6 + 3)."));
    EXPECT_FALSE(fight.game.snapshot().combat->bonusActionAvailable);
    EXPECT_TRUE(fight.game.snapshot().combat->actionAvailable);
    EXPECT_EQ(usesShown(fight.game, "Second Wind"), 0);
}

TEST(SecondWind, TheStatsPanelShowsOneUsePerShortRest)
{
    StagedFight fight = quietFight(1);
    const std::optional<LimitedResource> secondWind = resourceShown(fight.game, "Second Wind");

    ASSERT_TRUE(secondWind);
    EXPECT_EQ(secondWind->uses, 1);
    EXPECT_EQ(secondWind->maximum, 1);
    EXPECT_EQ(secondWind->recharge, Recharge::ShortRest);
}

TEST(SecondWind, NeverHealsPastMaximumHitPoints)
{
    StagedFight fight = quietFight(1, 28);

    fight.dice.forceDie(10, 8);
    fight.game.submit(SecondWindCommand{});

    EXPECT_EQ(hitPoints(fight.game), 30);
    EXPECT_THAT(fight.game.messages(), Contains("Second Wind: you regain 2 HP (1d10+1: 8 + 1)."));
}

TEST(SecondWind, OnceUsedItIsRefusedUntilAShortRestRechargesIt)
{
    StagedFight fight = quietFight(1, 5);
    fight.game.submit(SecondWindCommand{});
    const int afterFirst = hitPoints(fight.game);

    fight.game.submit(SecondWindCommand{});
    EXPECT_EQ(hitPoints(fight.game), afterFirst);
    EXPECT_THAT(fight.game.messages(), Contains("You have no Second Wind left. Rest to recover it."));

    fight.game.submit(ShortRestCommand{0});
    EXPECT_EQ(usesShown(fight.game, "Second Wind"), 1);
}

TEST(SecondWind, AtFullHealthItIsNotWasted)
{
    StagedFight fight = quietFight(1);
    fight.game.submit(SecondWindCommand{});

    EXPECT_EQ(usesShown(fight.game, "Second Wind"), 1);
    EXPECT_THAT(fight.game.messages(), Contains("You are already at full health."));
}

TEST(SecondWind, InCombatItNeedsYourBonusAction)
{
    StagedFight fight = fighterFight(1);
    startFight(fight);
    fight.game.submit(SecondWindCommand{}); // at full health: refused, nothing spent
    PlayerCharacter hero = fight.game.playerCharacter();
    hero.hitPoints = 10;
    fight.game.setPlayerCharacter(hero);
    fight.game.submit(SecondWindCommand{});
    hero = fight.game.playerCharacter();
    hero.resources.restore("second_wind", 1); // as if it had two uses
    hero.hitPoints = 10;
    fight.game.setPlayerCharacter(hero);

    fight.game.submit(SecondWindCommand{});

    EXPECT_EQ(hitPoints(fight.game), 10);
    EXPECT_THAT(fight.game.messages(), Contains("You have already used your bonus action this turn."));
    EXPECT_EQ(usesShown(fight.game, "Second Wind"), 1);
}

TEST(SecondWind, OnlyCharactersWithTheFeatureHaveIt)
{
    StagedFight fight = quietFight(1);
    fight.game.setPlayerCharacter(testHero());
    fight.game.submit(SecondWindCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("You don't have Second Wind."));
}

// --- Action Surge ------------------------------------------------------------------------------

TEST(ActionSurge, GivesAnotherActionOnYourTurn)
{
    StagedFight fight = fighterFight(2);
    startFight(fight);
    fight.game.submit(AttackCommand{});
    ASSERT_FALSE(fight.game.snapshot().combat->actionAvailable);

    fight.game.submit(ActionSurgeCommand{});

    EXPECT_TRUE(fight.game.snapshot().combat->actionAvailable);
    EXPECT_THAT(fight.game.messages(), Contains("Action Surge! You take an extra action."));
    fight.game.submit(AttackCommand{});
    EXPECT_EQ(linesContaining(fight.game, "You attack the goblin"), 2);
    EXPECT_EQ(usesShown(fight.game, "Action Surge"), 0);
}

TEST(ActionSurge, WithExtraAttackTheSurgedActionAttacksTwiceToo)
{
    StagedFight fight = fighterFight(5);
    startFight(fight);
    fight.game.submit(ActionSurgeCommand{});
    fight.game.submit(AttackCommand{});
    fight.game.submit(AttackCommand{});

    EXPECT_EQ(linesContaining(fight.game, "You attack the goblin"), 4);
}

TEST(ActionSurge, OnlyOncePerTurnEvenWithTwoUses)
{
    StagedFight fight = fighterFight(17);
    ASSERT_EQ(resourceShown(fight.game, "Action Surge")->maximum, 2);
    startFight(fight);

    fight.game.submit(ActionSurgeCommand{});
    fight.game.submit(ActionSurgeCommand{});

    EXPECT_EQ(usesShown(fight.game, "Action Surge"), 1);
    EXPECT_THAT(fight.game.messages(), Contains("You have already used Action Surge this turn."));
}

TEST(ActionSurge, OnlyWorksOnYourTurnInAFight)
{
    StagedFight fight = quietFight(2);
    fight.game.submit(ActionSurgeCommand{});

    EXPECT_EQ(usesShown(fight.game, "Action Surge"), 1);
    EXPECT_THAT(fight.game.messages(), Contains("Action Surge only works on your turn in a fight."));
}

TEST(ActionSurge, RechargesOnAShortRest)
{
    StagedFight fight = fighterFight(2, 1);
    startFight(fight);
    fight.game.submit(ActionSurgeCommand{});
    fight.dice.forceD20(15);
    fight.game.submit(AttackCommand{}); // kills the goblin: the fight is over
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Exploration);
    ASSERT_EQ(usesShown(fight.game, "Action Surge"), 0);

    fight.game.submit(ShortRestCommand{0});

    EXPECT_EQ(usesShown(fight.game, "Action Surge"), 1);
}

TEST(ActionSurge, WithoutUsesLeftItIsRefused)
{
    StagedFight fight = fighterFight(2);
    PlayerCharacter hero = fight.game.playerCharacter();
    hero.resources.spend("action_surge");
    fight.game.setPlayerCharacter(hero);
    startFight(fight);

    fight.game.submit(ActionSurgeCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("You have no Action Surge left. Rest to recover it."));
}

// --- Gaining the features ----------------------------------------------------------------------

TEST(FighterFeatures, LevellingUpIntoActionSurgeAddsItsUseToTheStatsPanel)
{
    StagedOptions options = withItems(fighterItems());
    options.extraFiles.emplace("levelling.json", fixtureFile("levelling", "levelling.json"));
    options.extraFiles.emplace("classes.json", fixtureFile("levelling", "classes.json"));
    StagedFight fight = quietFight(1, 30, options);
    ASSERT_FALSE(resourceShown(fight.game, "Action Surge"));

    fight.game.gainExperience(300);

    ASSERT_EQ(fight.game.snapshot().stats.level, 2);
    EXPECT_EQ(usesShown(fight.game, "Action Surge"), 1);
}

TEST(FighterFeatures, ANewFighterFromTheShippedDataStartsWithFightingStyleAndSecondWind)
{
    Game game{std::make_unique<SeededRandom>(7), loadContentDirectory(shippedGameDataDirectory()),
        CharacterChoice{AbilityScores{15, 12, 14, 10, 13, 8}, "fighter", "human"}};

    EXPECT_TRUE(game.snapshot().stats.choosingFightingStyle);
    EXPECT_EQ(usesShown(game, "Second Wind"), 1);
    EXPECT_FALSE(resourceShown(game, "Action Surge"));
}

TEST(FighterFeatures, TheShippedFighterGainsActionSurgeAtTwoAndExtraAttackAtFive)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    const auto fighterClass = std::find_if(content.classes.begin(), content.classes.end(),
        [](const ClassDefinition& definition) { return definition.id == "fighter"; });
    ASSERT_NE(fighterClass, content.classes.end());
    std::vector<std::pair<int, std::string>> features;
    for (const ClassFeature& feature : fighterClass->features) {
        features.emplace_back(feature.level, feature.id);
    }

    EXPECT_THAT(features, Contains(std::pair<int, std::string>{1, "fighting_style"}));
    EXPECT_THAT(features, Contains(std::pair<int, std::string>{1, "second_wind"}));
    EXPECT_THAT(features, Contains(std::pair<int, std::string>{2, "action_surge"}));
    EXPECT_THAT(features, Contains(std::pair<int, std::string>{5, "extra_attack"}));
}

} // namespace
} // namespace dungeon::test

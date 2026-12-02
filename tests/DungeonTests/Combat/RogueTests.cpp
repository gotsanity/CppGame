// Rogue class features (5e): Sneak Attack, Cunning Action and Expertise.

#include "Support/CombatTestSupport.h"
#include "Support/ItemTestSupport.h"
#include "Support/TestData.h"

#include "Core/Skills.h"
#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace dungeon::test {
namespace {

using ::testing::Contains;
using ::testing::HasSubstr;
using ::testing::Not;

std::string rogueItems()
{
    return itemsFile(R"j(
        { "id": "rapier", "name": "Rapier", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d8", "properties": ["finesse"] } },
        { "id": "shortsword", "name": "Shortsword", "glyph": ")", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["finesse", "light"] } },
        { "id": "mace", "name": "Mace", "glyph": ")", "kind": "weapon", "weapon": { "damage": "1d6" } },
        { "id": "shortbow", "name": "Shortbow", "glyph": "}", "kind": "weapon",
          "weapon": { "damage": "1d6", "properties": ["twoHanded"], "ranged": { "range": 80, "ammo": "arrow" } } },
        { "id": "arrow", "name": "Arrow", "glyph": "/", "kind": "misc", "stackable": true })j");
}

// STR 10, DEX 16 (+3), proficiency +2, 20 HP, AC 13, empty hands; a rogue at `level` with Sneak
// Attack (and Cunning Action from level 2).
PlayerCharacter rogue(int level = 1)
{
    PlayerCharacter hero = testHero();
    hero.abilities.strength = 10;
    hero.abilities.dexterity = 16;
    hero.unarmouredArmourClass = 10;
    hero.unarmed = Weapon{};
    hero.level = level;
    hero.className = "Rogue";
    hero.features.push_back(ClassFeature{1, "sneak_attack", "Sneak Attack"});
    if (level >= 2) {
        hero.features.push_back(ClassFeature{2, "cunning_action", "Cunning Action"});
    }
    return hero;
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

void equip(Game& game, const std::string& id, const std::string& name, std::optional<EquipmentSlot> to = {})
{
    ASSERT_TRUE(game.giveItem(id));
    game.submit(EquipCommand{slotOf(game, name), to});
}

// `character` with `weaponId` (named `weaponName`) in hand, `gap` empty squares west of a 40 HP,
// AC 12 goblin. With detectionRadius 0 it never notices you on its own.
StagedFight goblinFight(const PlayerCharacter& character, const std::string& weaponId,
    const std::string& weaponName, int detectionRadius = 0, int gap = 0)
{
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = detectionRadius;
    goblin.hitPoints = 40;
    const std::string row = "#@" + std::string(static_cast<std::size_t>(gap), '.') + "g...#";
    StagedFight fight = makeStagedFight({
        std::string(row.size(), '#'),
        row,
        "#>" + std::string(row.size() - 3, '.') + "#",
        std::string(row.size(), '#'),
    }, goblin.json(), withItems(rogueItems()));
    fight.game.setPlayerCharacter(character);
    if (!weaponId.empty()) {
        equip(fight.game, weaponId, weaponName);
    }
    return fight;
}

int goblinHitPoints(const Game& game)
{
    return game.snapshot().monsters.at(0).hitPoints;
}

// Attacks the unaware goblin from exploration: you win initiative (20 vs 1), then roll the two
// advantage d20s `high` and `low`.
void ambush(StagedFight& fight, int high = 15, int low = 3)
{
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.dice.forceD20(high);
    fight.dice.forceD20(low);
    fight.game.submit(AttackCommand{});
}

bool sneakAttackLogged(const Game& game)
{
    for (const std::string& line : game.messages()) {
        if (line.starts_with("Sneak Attack")) {
            return true;
        }
    }
    return false;
}

// --- Sneak Attack ------------------------------------------------------------------------------

TEST(SneakAttack, AFinesseHitWithAdvantageAddsSneakAttackDice)
{
    StagedFight fight = goblinFight(rogue(), "rapier", "Rapier");
    fight.dice.forceDie(8, 4); // rapier: 4 + 3
    fight.dice.forceDie(6, 5); // sneak attack: 5
    ambush(fight);

    EXPECT_THAT(fight.game.messages(),
        Contains("You attack the goblin: 15 + 5 = 20 vs AC 12, advantage (3 dropped), hit for 7 (1d8+3: 4 + 3)."));
    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +5 damage (1d6: 5)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 7 - 5);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(SneakAttack, ARangedHitWithAdvantageQualifiesToo)
{
    StagedFight fight = goblinFight(rogue(), "shortbow", "Shortbow", 0, 3);
    ASSERT_TRUE(fight.game.giveItem("arrow", 5));
    fight.dice.forceDie(6, 2); // shortbow: 2 + 3
    fight.dice.forceDie(6, 6); // sneak attack: 6
    ambush(fight);

    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +6 damage (1d6: 6)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 5 - 6);
}

TEST(SneakAttack, AppliesToAnAttackMadeThroughTargeting)
{
    // Two unaware 40 HP goblins in bow range (ids 1 and 2, 3 and 5 squares away): F opens
    // targeting, Tab picks the farther one, Enter shoots it with advantage and Sneak Attack.
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = 0;
    goblin.hitPoints = 40;
    StagedFight fight = makeStagedFight({
        "#########",
        "#@..g...#",
        "#>....g.#",
        "#########",
    }, goblin.json(), withItems(rogueItems()));
    fight.game.setPlayerCharacter(rogue());
    equip(fight.game, "shortbow", "Shortbow");
    ASSERT_TRUE(fight.game.giveItem("arrow", 5));

    fight.game.submit(TargetAttackCommand{});
    ASSERT_TRUE(fight.game.snapshot().targeting.has_value());
    fight.game.submit(NextTargetCommand{});
    const int target = fight.game.snapshot().targeting->target;
    fight.dice.forceD20(20); // you win initiative
    fight.dice.forceD20(1);
    fight.dice.forceD20(15); // advantage: 15 and 3
    fight.dice.forceD20(3);
    fight.dice.forceDie(6, 2); // shortbow: 2 + 3
    fight.dice.forceDie(6, 6); // sneak attack: 6
    fight.game.submit(ConfirmTargetCommand{});

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("advantage (3 dropped), hit for 5")));
    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +6 damage (1d6: 6)."));
    for (const MonsterView& monster : fight.game.snapshot().monsters) {
        EXPECT_EQ(monster.hitPoints, monster.id == target ? 40 - 5 - 6 : 40) << "goblin " << monster.id;
    }
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(SneakAttack, NotWithoutAdvantage)
{
    StagedFight fight = goblinFight(rogue(), "rapier", "Rapier", 6); // it spots you first
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);

    fight.dice.forceD20(15);
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});

    EXPECT_FALSE(sneakAttackLogged(fight.game));
    EXPECT_EQ(goblinHitPoints(fight.game), 33);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(SneakAttack, NotWithAWeaponThatIsNeitherFinesseNorRanged)
{
    StagedFight fight = goblinFight(rogue(), "mace", "Mace");
    fight.dice.forceDie(6, 4); // mace: 4 + 0 (STR 10)
    ambush(fight);

    EXPECT_FALSE(sneakAttackLogged(fight.game));
    EXPECT_EQ(goblinHitPoints(fight.game), 36);
}

TEST(SneakAttack, NotWithoutTheFeature)
{
    PlayerCharacter fighter = rogue();
    fighter.features.clear();
    StagedFight fight = goblinFight(fighter, "rapier", "Rapier");
    fight.dice.forceDie(8, 4);
    ambush(fight);

    EXPECT_FALSE(sneakAttackLogged(fight.game));
    EXPECT_EQ(goblinHitPoints(fight.game), 33);
}

TEST(SneakAttack, OnlyOncePerTurn)
{
    StagedFight fight = goblinFight(rogue(), "shortsword", "Shortsword");
    equip(fight.game, "shortsword", "Shortsword", EquipmentSlot::OffHand);
    fight.dice.forceDie(6, 1); // main hand: 1 + 3
    fight.dice.forceDie(6, 1); // sneak attack: 1
    ambush(fight);
    ASSERT_EQ(goblinHitPoints(fight.game), 40 - 4 - 1);

    // The goblin is still surprised, so the off-hand attack has advantage too, but no sneak attack.
    fight.dice.forceD20(15);
    fight.dice.forceD20(3);
    fight.dice.forceDie(6, 2); // off hand: 2 (no ability modifier)
    fight.game.submit(OffHandAttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("with your off-hand Shortsword: 15 + 5 = 20")));
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 4 - 1 - 2);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

// ceil(level / 2) d6: 1d6 at level 1, 3d6 at level 5, and it keeps growing past 5.
struct SneakDiceCase {
    int level;
    std::string dice;
};

class SneakAttackScaling : public ::testing::TestWithParam<SneakDiceCase> {};

TEST_P(SneakAttackScaling, DiceGrowEveryOddLevel)
{
    StagedFight fight = goblinFight(rogue(GetParam().level), "rapier", "Rapier");
    ambush(fight);

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("damage (" + GetParam().dice + ": ")));
}

INSTANTIATE_TEST_SUITE_P(SneakAttack, SneakAttackScaling,
    ::testing::Values(SneakDiceCase{1, "1d6"}, SneakDiceCase{2, "1d6"}, SneakDiceCase{3, "2d6"},
        SneakDiceCase{5, "3d6"}, SneakDiceCase{6, "3d6"}, SneakDiceCase{11, "6d6"}, SneakDiceCase{20, "10d6"}));

TEST(SneakAttack, ACriticalHitDoublesTheSneakAttackDice)
{
    StagedFight fight = goblinFight(rogue(3), "rapier", "Rapier");
    for (int i = 0; i < 4; ++i) {
        fight.dice.forceDie(6, 1);
    }
    ambush(fight, 20, 20);

    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +4 damage (4d6: 1 + 1 + 1 + 1)."));
}

// --- Cunning Action ----------------------------------------------------------------------------

// A level-2 rogue with Stealth expertise (+3 DEX, +4: Stealth +7) and a rapier, next to a goblin
// (WIS 10: passive Perception 10) that has spotted them; combat starts with the rogue first.
StagedFight cunningFight(int level = 2)
{
    PlayerCharacter hero = rogue(level);
    hero.skillProficiencies = {Skill::Stealth};
    hero.expertise = {Skill::Stealth};
    StagedFight fight = goblinFight(hero, "rapier", "Rapier", 6);
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    EXPECT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    return fight;
}

const CombatView& combat(const Snapshot& snapshot)
{
    return *snapshot.combat;
}

TEST(CunningAction, DashAddsASecondHelpingOfMovementForTheBonusAction)
{
    StagedFight fight = cunningFight();
    ASSERT_EQ(combat(fight.game.snapshot()).movementLeft, 6);

    fight.game.submit(CunningActionCommand{CunningAction::Dash});

    const Snapshot snapshot = fight.game.snapshot();
    EXPECT_EQ(combat(snapshot).movementLeft, 12);
    EXPECT_FALSE(combat(snapshot).bonusActionAvailable);
    EXPECT_TRUE(combat(snapshot).actionAvailable);
    EXPECT_THAT(fight.game.messages(), Contains("Cunning Action: you dash (+6 squares of movement)."));
}

TEST(CunningAction, IsOneBonusActionPerTurn)
{
    StagedFight fight = cunningFight();
    fight.game.submit(CunningActionCommand{CunningAction::Dash});
    fight.game.submit(CunningActionCommand{CunningAction::Dash});

    EXPECT_EQ(combat(fight.game.snapshot()).movementLeft, 12);
    EXPECT_THAT(fight.game.messages(), Contains("You have already used your bonus action this turn."));
}

TEST(CunningAction, NeedsTheFeatureFromLevelTwo)
{
    StagedFight fight = cunningFight(1);
    fight.game.submit(CunningActionCommand{CunningAction::Dash});

    EXPECT_EQ(combat(fight.game.snapshot()).movementLeft, 6);
    EXPECT_TRUE(combat(fight.game.snapshot()).bonusActionAvailable);
    EXPECT_THAT(fight.game.messages(), Contains("You don't have Cunning Action."));
}

TEST(CunningAction, HideOutOfEveryEnemysSightAlwaysWorks)
{
    PlayerCharacter hero = rogue(2);
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = 6;
    StagedFight fight = makeStagedFight({
        "#######",
        "#.#...#",
        "#.#...#",
        "#@..g.#",
        "#>....#",
        "#######",
    }, goblin.json(), withItems(rogueItems()));
    fight.game.setPlayerCharacter(hero);
    fight.dice.forceD20(20);
    fight.dice.forceD20(1);
    fight.game.advanceTicks(1);
    ASSERT_EQ(fight.game.snapshot().mode, GameMode::Combat);
    fight.game.submit(MoveCommand{Direction::North}); // behind the wall

    fight.game.submit(CunningActionCommand{CunningAction::Hide});

    EXPECT_TRUE(combat(fight.game.snapshot()).hidden);
    EXPECT_THAT(fight.game.messages(), Contains("Cunning Action: you hide where no enemy can see you."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(CunningAction, HideInSightIsAStealthCheckAgainstPassivePerception)
{
    StagedFight fight = cunningFight();
    fight.dice.forceD20(3); // 3 + 7 = 10 meets passive Perception 10
    fight.game.submit(CunningActionCommand{CunningAction::Hide});

    EXPECT_TRUE(combat(fight.game.snapshot()).hidden);
    EXPECT_THAT(fight.game.messages(),
        Contains("Cunning Action: you try to hide (Stealth): 3 + 7 = 10 vs passive Perception 10, hidden."));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(CunningAction, AFailedHideLeavesYouSeen)
{
    StagedFight fight = cunningFight();
    fight.dice.forceD20(2); // 9 < 10
    fight.game.submit(CunningActionCommand{CunningAction::Hide});

    EXPECT_FALSE(combat(fight.game.snapshot()).hidden);
    EXPECT_FALSE(combat(fight.game.snapshot()).bonusActionAvailable);
    EXPECT_THAT(fight.game.messages(),
        Contains("Cunning Action: you try to hide (Stealth): 2 + 7 = 9 vs passive Perception 10, seen."));

    fight.dice.forceD20(15); // one die: no advantage
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});
    EXPECT_FALSE(sneakAttackLogged(fight.game));
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(CunningAction, HidingGivesYourNextAttackAdvantageAndSoSneakAttack)
{
    StagedFight fight = cunningFight();
    fight.dice.forceD20(15);
    fight.game.submit(CunningActionCommand{CunningAction::Hide});
    ASSERT_TRUE(combat(fight.game.snapshot()).hidden);

    fight.dice.forceD20(4);
    fight.dice.forceD20(14);
    fight.dice.forceDie(8, 4);
    fight.dice.forceDie(6, 3);
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains(HasSubstr("14 + 5 = 19 vs AC 12, advantage (4 dropped)")));
    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +3 damage (1d6: 3)."));
    EXPECT_FALSE(combat(fight.game.snapshot()).hidden); // attacking gives you away
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 7 - 3);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(CunningAction, HidingAfterAttackingCarriesIntoYourNextTurnWithAFreshSneakAttack)
{
    StagedFight fight = cunningFight();
    fight.dice.forceD20(15); // a plain hit, no sneak attack
    fight.dice.forceDie(8, 4);
    fight.game.submit(AttackCommand{});
    fight.dice.forceD20(15);
    fight.game.submit(CunningActionCommand{CunningAction::Hide});

    fight.dice.forceD20(2); // the goblin's attack misses
    fight.game.submit(EndTurnCommand{});
    ASSERT_EQ(combat(fight.game.snapshot()).round, 2);
    ASSERT_TRUE(combat(fight.game.snapshot()).hidden);

    fight.dice.forceD20(14);
    fight.dice.forceD20(4);
    fight.dice.forceDie(8, 4);
    fight.dice.forceDie(6, 3);
    fight.game.submit(AttackCommand{});

    EXPECT_THAT(fight.game.messages(), Contains("Sneak Attack: +3 damage (1d6: 3)."));
    EXPECT_EQ(goblinHitPoints(fight.game), 40 - 7 - 7 - 3);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

TEST(CunningAction, BeingHiddenEndsWithYourNextTurn)
{
    StagedFight fight = cunningFight();
    fight.dice.forceD20(15);
    fight.game.submit(CunningActionCommand{CunningAction::Hide});
    fight.dice.forceD20(2);
    fight.game.submit(EndTurnCommand{}); // round 2: still hidden
    ASSERT_TRUE(combat(fight.game.snapshot()).hidden);

    fight.dice.forceD20(2);
    fight.game.submit(EndTurnCommand{}); // round 3: no longer

    EXPECT_FALSE(combat(fight.game.snapshot()).hidden);
    EXPECT_EQ(fight.dice.pending(), 0u);
}

// --- Expertise and skills ----------------------------------------------------------------------

// A staged room with a goblin far off, and the rogue fixture's classes (plus races, items and the
// levelling table), so createCharacter makes real rogues.
StagedFight rogueClassFight()
{
    StagedOptions options;
    options.extraFiles = {
        {"classes.json", fixtureFile("rogue", "classes.json")},
        {"races.json", fixtureFile("characters", "races.json")},
        {"items.json", fixtureFile("characters", "items.json")},
        {"levelling.json", fixtureFile("levelling", "levelling.json")},
    };
    StagedMonster goblin{"goblin", 'g'};
    goblin.detectionRadius = 0;
    return makeStagedFight({
        "##########",
        "#@......g#",
        "#>.......#",
        "##########",
    }, goblin.json(), options);
}

// Rolled STR 10, DEX 15, CON 12, INT 10, WIS 12, CHA 10; Human +1 to all: DEX 16 (+3), WIS 13 (+1).
const AbilityScores rolled{10, 15, 12, 10, 12, 10};

TEST(Expertise, ARogueDoublesItsProficiencyInItsExpertiseSkills)
{
    StagedFight fight = rogueClassFight();
    fight.game.createCharacter({rolled, "rogue", "human"});
    const PlayerCharacter& hero = fight.game.playerCharacter();

    EXPECT_TRUE(hero.hasFeature("expertise"));
    EXPECT_EQ(hero.skillModifier(Skill::Stealth), 3 + 2 * 2); // expertise
    EXPECT_EQ(hero.skillModifier(Skill::Acrobatics), 3 + 2);  // proficient
    EXPECT_EQ(hero.skillModifier(Skill::Perception), 1 + 2);  // proficient, WIS
    EXPECT_EQ(hero.skillModifier(Skill::Athletics), 0);       // untrained, STR 11
}

TEST(Expertise, GrowsWithTheProficiencyBonus)
{
    StagedFight fight = rogueClassFight();
    fight.game.createCharacter({rolled, "rogue", "human"});
    fight.game.gainExperience(6500); // level 5: proficiency +3

    EXPECT_EQ(fight.game.playerCharacter().skillModifier(Skill::Stealth), 3 + 2 * 3);
}

TEST(Expertise, IsChosenAtCreationFromTheProficientSkills)
{
    StagedFight fight = rogueClassFight();
    CharacterChoice choice{rolled, "rogue", "human"};
    choice.expertise = {Skill::Perception, Skill::Acrobatics};
    fight.game.createCharacter(choice);
    const PlayerCharacter& hero = fight.game.playerCharacter();

    EXPECT_EQ(hero.skillModifier(Skill::Perception), 1 + 4);
    EXPECT_EQ(hero.skillModifier(Skill::Acrobatics), 3 + 4);
    EXPECT_EQ(hero.skillModifier(Skill::Stealth), 3 + 2);
}

TEST(Expertise, AChoiceOutsideTheProficientSkillsOrOfTheWrongSizeIsRefused)
{
    StagedFight fight = rogueClassFight();
    CharacterChoice untrained{rolled, "rogue", "human"};
    untrained.expertise = {Skill::Stealth, Skill::Athletics};
    EXPECT_THROW(fight.game.createCharacter(untrained), std::invalid_argument);

    CharacterChoice tooFew{rolled, "rogue", "human"};
    tooFew.expertise = {Skill::Stealth};
    EXPECT_THROW(fight.game.createCharacter(tooFew), std::invalid_argument);

    CharacterChoice notARogue{rolled, "fighter", "human"};
    notARogue.expertise = {Skill::Stealth, Skill::Acrobatics};
    EXPECT_THROW(fight.game.createCharacter(notARogue), std::invalid_argument);
}

TEST(Expertise, AClassWithoutSkillDataIsUntrained)
{
    StagedFight fight = rogueClassFight();
    fight.game.createCharacter({rolled, "fighter", "human"});

    EXPECT_EQ(fight.game.playerCharacter().skillModifier(Skill::Stealth), 3);
}

std::string skillLoadError(const std::string& skillFields)
{
    const std::string classes = R"({ "classes": [ { "id": "rogue", "name": "Rogue", "hitDie": 8,
        "savingThrows": [], "startingGear": { "equip": [] }, )" + skillFields + " } ] }";
    try {
        loadContent(ContentFiles{{"config.json", stagedConfigJson()}, {"classes.json", classes}});
    }
    catch (const ContentError& error) {
        return error.what();
    }
    ADD_FAILURE() << "expected a ContentError";
    return {};
}

TEST(RogueData, TheShippedRogueHasItsFeaturesSkillsAndExpertise)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());
    const auto rogueClass = std::find_if(content.classes.begin(), content.classes.end(),
        [](const ClassDefinition& definition) { return definition.id == "rogue"; });
    ASSERT_NE(rogueClass, content.classes.end());
    std::vector<std::pair<int, std::string>> features;
    for (const ClassFeature& feature : rogueClass->features) {
        features.emplace_back(feature.level, feature.id);
    }
    EXPECT_THAT(features, Contains(std::pair<int, std::string>{1, "sneak_attack"}));
    EXPECT_THAT(features, Contains(std::pair<int, std::string>{1, "expertise"}));
    EXPECT_THAT(features, Contains(std::pair<int, std::string>{2, "cunning_action"}));
    EXPECT_EQ(rogueClass->expertise.size(), 2u);
    EXPECT_THAT(rogueClass->expertise, Contains(Skill::Stealth));
}

TEST(Expertise, ClassSkillDataIsValidated)
{
    EXPECT_THAT(skillLoadError(R"("skills": ["stealth", "lockpicking"])"), HasSubstr("skills[1]"));
    EXPECT_THAT(skillLoadError(R"("skills": ["stealth"], "expertise": ["perception"])"), HasSubstr("expertise[0]"));
}

} // namespace
} // namespace dungeon::test

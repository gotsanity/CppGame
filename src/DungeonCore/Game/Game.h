#pragma once

#include "Combat/Encounter.h"
#include "Combat/MonsterAi.h"
#include "Combat/PlayerGear.h"
#include "Combat/SavingThrow.h"
#include "Combat/Targeting.h"
#include "Combat/TurnBudget.h"
#include "Core/RandomSource.h"
#include "Entities/PlayerCharacter.h"
#include "Data/ContentSet.h"
#include "Entities/Monster.h"
#include "Game/CharacterCreation.h"
#include "Items/Inventory.h"
#include "Items/Item.h"
#include "Items/Merchant.h"
#include "Game/Command.h"
#include "Game/GameMode.h"
#include "Game/MessageLog.h"
#include "Game/PlayerStats.h"
#include "Game/Settings.h"
#include "Game/Snapshot.h"
#include "Game/TargetAction.h"
#include "World/Floor.h"
#include "World/FloorGenerator.h"
#include "World/Position.h"
#include "World/RevealMap.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// The facade over all game rules, and the only thing the executable talks to.
//   input:  submit(Command) for discrete player commands, advanceTicks(n) for real time
//   output: snapshot() (read-only state to draw) and messages() (the message log)
class Game {
public:
    // Every random decision draws from `random`; the same seed gives the same game.
    // `settings` holds the timing values (movement interval, ...); defaults are the shipped tuning.
    // The content set is otherwise empty: fine for tests that need no definitions.
    explicit Game(std::unique_ptr<RandomSource> random, Settings settings = {});
    // `content` is everything loaded from the JSON data files (Data/ContentLoader.h),
    // including the settings from config.json.
    Game(std::unique_ptr<RandomSource> random, ContentSet content);
    // As above, with every floor built by `generator` instead of the per-floor choice among the
    // shipped generators (nullptr keeps that choice).
    // For tests that stage exact geometry (see tests/DungeonTests/Support/StagedGame.h).
    Game(std::unique_ptr<RandomSource> random, ContentSet content, std::unique_ptr<FloorGenerator> generator);
    // A run whose character is made from `choice` (see createCharacter): no creation screens.
    Game(std::unique_ptr<RandomSource> random, ContentSet content, const CharacterChoice& choice);
    // A run that starts in character creation: the six ability scores are rolled at once (4d6
    // drop lowest, STR to CHA), then ChooseClass/ChooseRace/ConfirmCharacter commands finish
    // the character (see Snapshot::creation). Throws std::invalid_argument if the content has
    // no classes or no races.
    Game(std::unique_ptr<RandomSource> random, ContentSet content, StartCharacterCreation);

    void submit(const Command& command);
    void advanceTicks(int ticks);

    Snapshot snapshot() const;
    const std::vector<std::string>& messages() const { return log_.lines(); }

    // The tuning values this game was built with (tick rate, movement interval, chord window, ...).
    const Settings& settings() const { return content_.settings; }

    // Puts a monster of definition `definitionId` (from monsters.json) on `position` of the
    // current floor, unaware, with its wander timer started. Returns its id (as in MonsterView).
    // Throws std::invalid_argument for an unknown id or a square that isn't free walkable floor.
    // Floors get their monsters automatically; this is for staging exact scenarios in tests.
    int placeMonster(std::string_view definitionId, Position position);

    // Puts `quantity` of item `itemId` (from items.json) on `position` of the current floor (any
    // walkable square; several things may share one). Returns its id (as in FloorItemView).
    // Throws std::invalid_argument for an unknown id, a square that isn't walkable, a quantity
    // below 1, or more than 1 of an item that doesn't stack. For staging tests; floors get their
    // items from monster drops.
    int placeItem(std::string_view itemId, Position position, int quantity = 1);
    // Puts a pile of `amount` gold on `position`, as placeItem. Returns its id.
    int placeGold(Position position, int amount);
    // Puts `quantity` of item `itemId` straight into the inventory (starting gear, merchant
    // purchases, test staging). Returns false, adding nothing, when it needs a slot and the
    // inventory is full. Throws as placeItem for a bad id or quantity.
    bool giveItem(std::string_view itemId, int quantity = 1);
    // As placeItem / giveItem with one magic item: `magic`'s +N and properties (by id). Throws
    // std::invalid_argument for an unknown property id or an invalid magic item (a +N outside
    // +0..+3, a +N on a kind that can't take one, a property the kind can't carry, a repeat).
    int placeItem(std::string_view itemId, Position position, const ItemMagic& magic);
    bool giveItem(std::string_view itemId, const ItemMagic& magic);
    // Drops on `position` what a dying monster of `monsterId` would (its loot table, with magic
    // rolled for the current depth), drawing from the run's RandomSource. Monster deaths use
    // this; it is public for staging tests (e.g. sampling the loot of a depth).
    void dropLootFor(std::string_view monsterId, Position position);

    // Where the merchant stands on the current floor, revealed or not; nullopt on floors without
    // one. Floors whose depth is a multiple of Settings::merchant.everyFloors get one
    // automatically, in a region away from the start and the down-stair.
    std::optional<Position> merchantPosition() const;
    // Puts the merchant (with stock rolled for the current depth) on `position`, replacing any
    // merchant already on the floor. Throws std::invalid_argument for a square that isn't free
    // walkable floor. For staging tests.
    void placeMerchant(Position position);

    // How far the player reveals outside rooms. Starts at Settings::revealRadius; a character trait
    // overrides it (Elf Keen Senses: 5) through setPlayerRevealRadius, which takes effect from the
    // player's next step and lasts across floors.
    int playerRevealRadius() const { return revealRadius_; }
    void setPlayerRevealRadius(int radius);

    // The player's combat numbers (abilities, proficiency, HP, AC, speed, weapon). A new game
    // starts with placeholderCharacter(); character creation and equipment replace it here.
    const PlayerCharacter& playerCharacter() const { return character_; }
    // Also applies the character's racial trait (e.g. a larger reveal radius) and recomputes its
    // AC from its abilities and equipment (whose Items index this game's ContentSet::items).
    void setPlayerCharacter(const PlayerCharacter& character);

    // Builds the level-1 character `choice` describes (Entities/CharacterBuilder.h) from this
    // game's classes and races and makes it the player's; ends character creation if it is
    // running. Throws std::invalid_argument for an unknown class or race id.
    void createCharacter(const CharacterChoice& choice);

    // Adds `amount` XP (logged) and gains every level whose threshold it crosses (Entities/
    // Levelling.h), each announced in the log with its gains. Kills award their CR's XP through
    // this; it is public for other XP sources and for staging tests.
    void gainExperience(int amount);

private:
    // Levelling (Game/GameLevelling.cpp).
    void handle(const ImproveAbilitiesCommand& command);
    void fillLevellingStats(PlayerStats& stats) const;
    // Fighter features (Game/GameFighter.cpp).
    void handle(const ChooseFightingStyleCommand& command);
    void handle(const SecondWindCommand& command);
    void handle(const ActionSurgeCommand& command);
    void fillFighterStats(PlayerStats& stats) const;
    void handle(const MoveCommand& command);
    void handle(const StopMovingCommand& command);
    void handle(const PauseCommand& command);
    void handle(const DescendCommand& command);
    void handle(const AttackCommand& command);
    void handle(const EndTurnCommand& command);
    void handle(const ChooseClassCommand& command);
    void handle(const ChooseRaceCommand& command);
    void handle(const ConfirmCharacterCommand& command);
    // Character creation (Game/GameCharacter.cpp).
    void updateCreationPreview();
    const ClassDefinition* findClass(std::string_view id) const;
    const RaceDefinition* findRace(std::string_view id) const;
    // How close a monster must come to spot the player: its detection radius, less the
    // player's trait detection range bonus (never below 0).
    int detectionRadiusAgainstPlayer(const Monster& monster) const;
    void handle(const PickUpCommand& command);
    void handle(const UseItemCommand& command);
    void handle(const DropItemCommand& command);
    // Equipment (Game/GameEquipment.cpp).
    void handle(const EquipCommand& command);
    void handle(const UnequipCommand& command);
    void handle(const DropEquippedCommand& command);
    void handle(const OffHandAttackCommand& command);
    // May the player change gear in `slot` now? Logs why not.
    bool canChangeGear(EquipmentSlot slot);
    // Recomputes the derived AC (Combat/PlayerGear.h) after the character or its gear changed.
    void refreshArmourClass();
    // The stats panel's equipment list: every slot, in order, with what is in it.
    std::vector<EquippedItem> equipmentView() const;
    // `character` wearing and wielding `characterClass`'s starting gear, with AC to match.
    PlayerCharacter outfitted(PlayerCharacter character, const ClassDefinition& characterClass) const;
    void handle(const BuyCommand& command);
    void handle(const SellCommand& command);
    void handle(const LeaveMerchantCommand& command);
    // Rogue (Game/GameRogue.cpp).
    void handle(const CunningActionCommand& command);
    // Cunning Action: Hide (Combat/Hide.h).
    void hide();
    // At the end of the player's turn: a hide from an earlier round wears off.
    void endHiddenAtEndOfTurn();
    // Targeting (Combat/Targeting.h): the orchestration is in GameTargeting.cpp.
    void handle(const TargetAttackCommand& command);
    void handle(const NextTargetCommand& command);
    void handle(const PreviousTargetCommand& command);
    void handle(const ConfirmTargetCommand& command);
    void handle(const CancelTargetingCommand& command);
    // The generic entry point for anything that needs a creature as its target ("a creature
    // within range R for action X"): with no valid target, logs `noTargetMessage` and returns;
    // with exactly one and no area, resolves `action` on it at once; otherwise starts targeting
    // with the last target preselected if valid (else the nearest) and logs the selection. The
    // caller checks beforehand that the action can be paid for (turn, action, ammo, slot).
    void requestTarget(const TargetingRequest& request, const TargetAction& action, const std::string& noTargetMessage);
    // The valid targets for `request` from where the player stands, nearest first.
    std::vector<int> validTargetsFor(const TargetingRequest& request) const;
    void selectTarget(std::size_t index); // while targeting: select candidates[index] and log it
    void resolveTargetAction(const WeaponAttackAction& action, Monster& target);
    // Spells and Channel Divinity (Magic/Spellcasting.h): the orchestration is in GameSpells.cpp.
    void handle(const CastSpellCommand& command);
    void handle(const TurnUndeadCommand& command);
    void resolveTargetAction(const CastSpellAction& action, Monster& target);
    // Pays for spell `spell` (slot, action) and resolves it on `target` (nullptr: a self spell).
    void castSpell(std::size_t spell, Monster* target);
    // Why spell `spell` can't be cast now (unknown, no slot, action used), or nullopt.
    std::optional<std::string> castingRefusal(std::size_t spell) const;
    // The Wizard (Game/GameWizard.cpp): reading the spell scroll in inventory slot `slot` (copy it
    // into the spellbook), and Arcane Recovery during a short rest.
    void readScroll(int slot);
    void arcaneRecovery();
    // The undead within Turn Undead's reach (30 ft, line of sight), by id.
    std::vector<int> undeadInTurningRange() const;
    void turnUndead();
    // A spell's damage to a monster: wakes it (it joins the fight) and breaks turning. Returns
    // true if it is down to 0 HP; the caller kills it (killMonster) once the whole spell is done.
    bool damageMonsterWithSpell(Monster& target, int damage);
    // Damage to the player (a monster's attack, its own area spell): resistances from race and gear
    // apply (Combat/PlayerGear.h playerResistances). At 0 HP the player dies, `killer` going to the
    // graveyard and the log saying "Killed by <killedBy>".
    void damagePlayer(
        int damage, std::optional<DamageType> type, const std::string& killer, const std::string& killedBy);
    // The player's saving throw with `ability` (proficiency if the class has it; Lucky applies).
    SavingThrowResult playerSavingThrow(Ability ability, int difficultyClass);
    std::optional<SpellcastingView> spellcastingView() const;
    std::optional<TargetingView> targetingView() const;
    // Rests (Entities/Rest.h): the orchestration is in GameRest.cpp.
    void handle(const ShortRestCommand& command);
    // Why a short rest isn't allowed now, or nullopt if it is.
    std::optional<std::string> shortRestRefusal() const;
    // Descending: the automatic long rest.
    void takeLongRest();

    // Generates the floor at `depth` (seeded from the run seed + depth), replacing the current
    // one, and puts the player on its start square. The one place floors are created. The new
    // floor starts hidden except for what the player reveals from the start.
    void enterFloor(int depth);
    void advanceOneTick();
    void placeMonstersOnFloor(std::uint64_t floorSeed);
    void wanderMonsters();
    void wander(Monster& monster);
    int rollWanderTicks(const Monster& monster, RandomSource& random) const;
    bool isOccupied(Position position) const;
    // Every unaware monster within its detection radius and with line of sight to the player
    // becomes aware. Exploring, that starts combat; in combat, they join the initiative order.
    void checkDetection();
    // Combat (Combat/): the turn loop. Game orchestrates; the rules live in Combat/.
    void startCombat();
    void endCombat();
    InitiativeEntry rollInitiativeFor(int combatant);
    TurnBudget turnBudgetFor(int combatant) const;
    // Ends the active combatant's turn, then plays monster turns until it is the player's turn
    // again (or the fight or the player is over).
    void endTurn();
    void runMonsterTurns();
    // Plays one monster's turn as its AI archetype plans it (Combat/MonsterAi.h). Returns true if
    // the monster fled out of the player's sight and so escapes the fight.
    bool takeMonsterTurn(Monster& monster);
    // The player's weapon attack on `target` with the weapon in `hand`, paid from the action
    // (main hand) or the bonus action (off hand); a ranged weapon uses up one ammo. Kills and
    // ends combat as needed.
    // One attack roll of `attack` against `target`, logged, with its damage, death, XP and loot.
    void strike(Monster& target, const PlayerWeaponAttack& attack, Hand hand);
    // A monster at 0 HP dies: XP, loot, it leaves the fight (which may end).
    void killMonster(Monster& target);
    // A turned monster that takes `damage` > 0 stops being turned.
    void breakTurning(Monster& target, int damage);
    // Whether `monster` is in reach of the weapon in `hand` (and in sight, past one square).
    bool inReach(const Monster& monster, Hand hand) const;
    // The nearest monster in reach (lowest id on a tie), only those in the fight if `inFightOnly`.
    Monster* nearestInReach(Hand hand, bool inFightOnly);
    void playerAttack(Monster& target, Hand hand = Hand::Main);
    // The monster an attack with `hand` goes at: `id` if given, else the nearest in reach
    // (lowest id on a tie). nullptr, with a log line, when there is none.
    Monster* attackTarget(std::optional<int> id, Hand hand);
    // Exploring, the player attacks `target` (by walking into it or with the attack command):
    // combat starts, and the attack is the player's first action.
    void attackFromExploration(Monster& target);
    // The player attacks `target`, which isn't in the fight yet: the surprise rule
    // (Combat/Surprise.h) decides whether it loses its first turn, and it becomes aware.
    void checkSurprise(Monster& target);
    // Has this monster had a turn in the current fight yet? (False outside a fight.)
    bool hasActedThisFight(int monsterId) const;
    void monsterAttack(const Monster& attacker, MonsterAttackKind kind);
    // Does the player's next attack on `target` have advantage (before any disadvantage cancels
    // it)? Yes against a monster that hasn't noticed them or is surprised, or while hidden.
    bool hasAdvantageAgainst(const Monster& target) const;
    // Ends combat if no aware monster is left. Returns true if it did.
    bool endCombatIfNoHostiles();
    int armourClassOf(const Monster& monster) const;
    // Creates a monster of `definition` on `position` with the current depth's stat boost; its
    // wander timer draws from `wanderRandom`. Returns its id.
    int spawnMonster(std::size_t definition, Position position, RandomSource& wanderRandom);
    bool isPlayersTurn() const;
    void combatStep(Direction direction);
    Monster* monsterAt(Position position);
    Monster* monsterById(int id);
    const MonsterDefinition& definitionOf(const Monster& monster) const;
    std::optional<CombatView> combatView() const;
    // Reveals around the player: inside a Room, the whole room and its walls; anywhere else
    // (corridors, caves), every square within the player's reveal radius.
    void revealAroundPlayer();
    void stepPlayer(Direction direction, bool reportBump);
    // Items (Items/): the orchestration is in GameItems.cpp.
    // Picks up everything on the player's square; `reportNothing` logs when there is nothing.
    void pickUpHere(bool reportNothing);
    // A dead monster's drop (from its loot table) lands on its square (dropLootFor).
    void dropLoot(const Monster& monster);
    // The item `itemId` names, after checking `quantity` suits it (throws std::invalid_argument).
    std::size_t itemDefinitionFor(std::string_view itemId, int quantity) const;
    // Magic items (Items/MagicItems.h).
    // One `itemId` carrying `magic`, validated (throws std::invalid_argument).
    Item magicItemFor(std::string_view itemId, const ItemMagic& magic) const;
    // The name shown for `item` everywhere ("Longsword +1 (Flaming)"), its magic in words ("" when
    // mundane), and its price.
    std::string itemNameOf(const Item& item) const;
    std::string itemDescriptionOf(const Item& item) const;
    int itemValueOf(const Item& item) const;
    // Rolls depth-scaled magic onto freshly stocked or dropped items.
    void rollMagicOnto(std::vector<Item>& items, RandomSource& random) const;
    // Puts `item` (or, with gold > 0, a pile of that much gold) on `position`; returns its id.
    int addFloorItem(Position position, const Item& item, int gold = 0);
    std::vector<FloorItemView> floorItemViews() const;
    std::vector<InventorySlotView> inventoryView() const;
    // Dead mode: the run as the graveyard records it; otherwise empty. Game writes no files: the
    // executable passes this to the graveyard (Graveyard/GraveyardRecorder.h).
    std::optional<RunRecord> finishedRun() const;
    // Merchant (Items/Merchant.h): the orchestration is in GameMerchant.cpp.
    // On a merchant floor, puts the merchant in a region chosen from the floor seed.
    void placeMerchantOnFloor(std::uint64_t floorSeed, Position start, Position downStair);
    bool isMerchantAt(Position position) const;
    // Walking into the merchant: start trading.
    void openShop();
    // False (with a log line) unless the player is trading.
    bool checkTrading();
    std::optional<ShopView> shopView() const;

    std::unique_ptr<RandomSource> random_;
    ContentSet content_;
    // Builds every floor when set (tests staging exact geometry); otherwise each floor's
    // generator is chosen from the shipped ones (World/FloorGeneratorSelection.h).
    std::unique_ptr<FloorGenerator> fixedGenerator_;
    std::uint64_t runSeed_; // every floor's seed derives from this and its depth
    int depth_ = 1;         // the depth rating: the current floor's level, starting at 1
    Floor floor_;
    RevealMap revealed_; // reveal state of floor_; enterFloor replaces both together
    Position player_;
    int revealRadius_ = 0; // set from settings in the constructor
    std::uint64_t tick_ = 0;
    bool paused_ = false;
    GameMode mode_ = GameMode::Exploration;
    std::vector<Monster> monsters_; // on the current floor; replaced by enterFloor
    int nextMonsterId_ = 1;
    std::optional<Direction> heldMove_;
    int ticksUntilNextStep_ = 0;
    MessageLog log_;
    PlayerStats stats_ = placeholderPlayerStats(); // level, XP, gold, equipment (HP and AC come from character_)
    PlayerCharacter character_ = placeholderCharacter();
    std::optional<Encounter> encounter_; // the fight, in Combat mode only
    bool attackedThisTurn_ = false;      // the player took the Attack action this turn (two-weapon fighting)
    bool sneakAttackUsedThisTurn_ = false; // Sneak Attack is once per turn
    std::optional<int> hiddenSinceRound_;   // Combat: hidden (Cunning Action) since this round
    std::string killer_;                 // Dead mode: who killed the player
    std::optional<CreationView> creation_; // CharacterCreation mode only
    Inventory inventory_;
    std::vector<FloorItem> floorItems_; // on the current floor; cleared by enterFloor
    int nextFloorItemId_ = 1;
    std::optional<Merchant> merchant_; // on the current floor; replaced by enterFloor
    bool shortRestTaken_ = false;      // this floor's short rest is used; enterFloor resets it
    // Targeting in progress: what for, the valid targets (nearest first) and the selected one.
    struct TargetingState {
        TargetingRequest request;
        TargetAction action;
        std::vector<int> candidates;
        std::size_t selected = 0;
    };
    std::optional<TargetingState> targeting_;
    std::optional<int> lastTargetId_; // the monster the player last attacked or targeted
};

} // namespace dungeon

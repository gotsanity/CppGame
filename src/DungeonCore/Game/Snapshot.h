#pragma once

#include "Combat/Encounter.h"
#include "Game/CharacterCreation.h"
#include "Game/GameMode.h"
#include "Game/PlayerStats.h"
#include "Graveyard/RunRecord.h"
#include "Items/ItemDefinition.h"
#include "World/Floor.h"
#include "World/Position.h"
#include "World/RevealMap.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// What the executable may know about one monster on the current floor.
struct MonsterView {
    int id = 0;           // stable while the monster lives (use it to name targets)
    std::string name;
    char glyph = '?';
    Position position;
    int hitPoints = 0;
    bool aware = false;   // has it noticed the player? (unaware monsters can be surprised)
};

// Something lying on a revealed square of the current floor: an item stack or a pile of gold.
struct FloorItemView {
    int id = 0;
    std::string name; // "gold" for a pile of gold
    char glyph = '?'; // '$' for gold
    Position position;
    int quantity = 1; // gold: the number of gold pieces
    bool gold = false;
    int enhancement = 0;                 // a magic item's +N (the name shows it too)
    std::vector<std::string> properties; // a magic item's property names (the name shows them too)
};

// One inventory slot (Snapshot::inventory[i] is slot i, as UseItemCommand/DropItemCommand use).
struct InventorySlotView {
    std::string name;
    char glyph = '?';
    ItemKind kind = ItemKind::Misc;
    int quantity = 1;
    bool usable = false; // UseItemCommand does something with it (a potion, a spell scroll)
    bool equippable = false; // EquipCommand can wear or wield it
    // Its magic in words, e.g. "+1 to hit and damage; Flaming: +1d6 fire damage on a hit"
    // ("" for a mundane item). The name shows the +N and every property too.
    std::string description;
};

// One thing the merchant sells.
struct ShopOfferView {
    std::string name;
    char glyph = '?';
    ItemKind kind = ItemKind::Misc;
    int quantity = 1; // how many the merchant has left
    int price = 0;    // gold for one (magic adds to it)
    std::string description; // its magic in words, as InventorySlotView::description
};

// The merchant's shop, while trading (Merchant mode).
struct ShopView {
    std::vector<ShopOfferView> offers; // BuyCommand::offer indexes this
    // What the merchant pays for one of each inventory slot's item (parallel to Snapshot::inventory);
    // 0 means it won't buy it.
    std::vector<int> sellPrices;
};

// One place in the initiative order.
struct InitiativeView {
    int id = playerCombatant; // playerCombatant (0) for the player, else the monster's MonsterView::id
    std::string name;         // "You" for the player
    int total = 0;            // d20 + DEX modifier
};

// The state of the fight, while there is one.
struct CombatView {
    std::vector<InitiativeView> order; // who acts when, first to last
    int activeId = playerCombatant;    // whose turn it is (an id from `order`)
    int round = 1;
    // What the active combatant has left this turn.
    int movementLeft = 0; // squares
    bool actionAvailable = false;
    bool bonusActionAvailable = false;
    // The player is hidden (Cunning Action: Hide): their next attack has advantage.
    bool hidden = false;
};

// Targeting in progress (Combat/Targeting.h): who can be targeted and who is.
struct TargetingView {
    std::string action;          // what the target is for, as the log says it ("your Shortbow")
    int range = 0;               // squares
    int areaRadius = 0;          // 0: single target; 1: the target and the 8 squares around it
    std::vector<int> candidates; // MonsterView ids of the valid targets, nearest first
    int target = 0;              // the selected one (one of `candidates`): highlight it
    // With an area: the walkable squares it covers around the target (draw them as the preview),
    // and who stands there: MonsterView ids, plus playerCombatant (0) when you are caught in it.
    std::vector<Position> area;
    std::vector<int> affected;
};

// One spell the player can cast now (Magic/Spellcasting.h castableSpells).
struct SpellView {
    std::string id; // what CastSpellCommand takes
    std::string name;
    int level = 0;            // 0: a cantrip
    bool bonusAction = false; // casting it costs the bonus action instead of the action
    bool area = false;        // a 3x3 area: it can catch you too
    bool self = false;        // cast on yourself (healing): no target
    int rangeSquares = 0;
    bool slotAvailable = true; // a cantrip, or a slot of its level or higher is left
    std::string description;
};

// The player's spellcasting, for casters.
struct SpellcastingView {
    std::string ability; // "WIS", "INT"
    int saveDc = 0;
    int attackBonus = 0;
    std::vector<SpellView> spells; // in data order
    bool turnUndead = false;       // has Channel Divinity (Turn Undead): TurnUndeadCommand
    // A spellbook caster (the Wizard): `spells` is its spellbook (what it can cast now); it adds
    // spells by using scrolls (UseItemCommand).
    bool spellbook = false;
};

// A read-only copy of everything the executable may draw. Built by Game::snapshot().
// Later tickets add fields (target, ...) here.
struct Snapshot {
    Floor floor;        // the whole floor; draw only the squares `revealed` marks
    RevealMap revealed; // which squares of `floor` the player has revealed
    Position playerPosition;
    std::uint64_t tick = 0;
    PlayerStats stats;
    bool paused = false;
    GameMode mode = GameMode::Exploration;
    // The monsters on revealed squares of the current floor (hidden ones are left out).
    std::vector<MonsterView> monsters;
    // Set only in Combat mode.
    std::optional<CombatView> combat;
    // Dead mode: what killed the player ("goblin"); empty while alive.
    std::string killer;
    // Set only in CharacterCreation mode: the rolls, the choices and the resulting character.
    std::optional<CreationView> creation;
    // Items and gold on revealed squares of the current floor (hidden ones are left out).
    std::vector<FloorItemView> items;
    // The player's pack, slot by slot (at most Inventory::capacity slots).
    std::vector<InventorySlotView> inventory;
    // Where the merchant stands, if there is one on this floor and its square is revealed.
    std::optional<Position> merchant;
    // Set only in Merchant mode.
    std::optional<ShopView> shop;
    // The seed the run was started from (show it: entering it starts a run on the same floors).
    // Empty when the game's random source has no seed (scripted test dice).
    std::optional<std::uint64_t> seed;
    // Dead mode only: the finished run, as the graveyard records it (Graveyard/Graveyard.h).
    std::optional<RunRecord> finishedRun;
    // Set only while choosing a target (Tab / Shift+Tab, Enter, Esc in the executable).
    std::optional<TargetingView> targeting;
    // Casters only: the casting menu (spell save DC, attack bonus and the spells castable now).
    std::optional<SpellcastingView> spellcasting;
};

} // namespace dungeon

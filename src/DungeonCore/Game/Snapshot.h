#pragma once

#include "Combat/Encounter.h"
#include "Game/CharacterCreation.h"
#include "Game/GameMode.h"
#include "Game/PlayerStats.h"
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
};

} // namespace dungeon

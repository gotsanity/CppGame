#pragma once

#include "Data/MonsterDefinition.h"
#include "Game/Settings.h"
#include "World/Floor.h"
#include "World/Position.h"

#include <functional>
#include <optional>
#include <vector>

namespace dungeon {

// Which of its attacks a monster uses at the end of its turn.
enum class MonsterAttackKind {
    Melee,  // MonsterDefinition::attack, on an adjacent player
    Ranged, // MonsterDefinition::rangedAttack
    Spell,  // MonsterDefinition::spell
};

// What a monster sees at the start of its combat turn.
struct MonsterTurnSituation {
    const Floor& floor;
    const MonsterDefinition& definition;
    Position self;
    Position player;
    int hitPoints = 0;
    int maxHitPoints = 0;
    int movement = 0; // squares it may move this turn
    // Where the other aware monsters (its allies in the fight) stand.
    std::vector<Position> allies;
    // Squares other creatures stand on (the player, other monsters). The monster's own starting
    // square is never treated as blocked.
    std::function<bool(Position)> isOccupied;
    MonsterAiSettings tuning;
    // Turned (Turn Undead): it runs from the player and never attacks, even when cornered.
    bool turned = false;
};

// What it does: walk `steps` (adjacent squares, in order, at most `movement` of them), then make
// `attack` if set. A fleeing monster only runs, unless it is cornered next to the player.
struct MonsterTurnPlan {
    std::vector<Position> steps;
    std::optional<MonsterAttackKind> attack;
    bool fleeing = false;
};

// The AI archetypes (5e-flavoured, no reactions or opportunity attacks):
//   Brute:      charge to the player and attack in melee; if it can't reach this turn, use a
//               ranged attack if it has one in range and line of sight.
//   Skirmisher: back off to `keepDistance` squares (staying in range and sight where it can),
//               close in only as far as needed to get in range and sight, then shoot.
//   Caster:     as a skirmisher with its spell, but also stays behind its allies: at least one
//               square farther from the player than the nearest ally.
//   Cowardly (any archetype): below `fleeBelowPercent` of its HP it runs from the player.
// Any archetype that ends up next to the player (cornered) attacks in melee.
//   Turned (any archetype, Turn Undead): it runs as a fleeing monster does, but never attacks.
MonsterTurnPlan planMonsterTurn(const MonsterTurnSituation& situation);

// True if a cowardly monster at `hitPoints` of `maxHitPoints` should flee.
bool shouldFlee(const MonsterDefinition& definition, int hitPoints, int maxHitPoints, const MonsterAiSettings& tuning);

} // namespace dungeon

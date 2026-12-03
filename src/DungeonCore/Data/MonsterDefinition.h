#pragma once

#include "Core/Abilities.h"
#include "Core/DamageType.h"
#include "Core/Dice.h"
#include "Game/Settings.h"

#include <compare>
#include <optional>
#include <string>

namespace dungeon {

// A monster's attack, as a 5e stat block gives it: "Scimitar: +4 to hit, 1d6+2 slashing".
// The to-hit bonus and the damage modifier already include the ability modifier and proficiency.
struct MonsterAttack {
    std::string name = "Strike";
    int toHit = 0;
    DiceExpression damage{1, 4, 0};
    // How far it reaches, in squares (gridDistance). Melee attacks reach 1; a ranged attack or
    // spell gives its 5e normal range in feet in monsters.json ("range": 80 is 16 squares).
    int range = 1;
    // Optional 5e damage type ("damageType": "poison"), for resistances. Untyped damage is never
    // resisted.
    std::optional<DamageType> damageType;
};

// A monster type's combat numbers (5e stat block, trimmed to what the game uses so far).
struct MonsterStats {
    int hitPoints = 1;
    int armourClass = 10;
    int speed = 30; // feet per turn; 5 ft = one square
    AbilityScores abilities;
};

// How a monster fights (its AI archetype), from monsters.json "ai".
enum class MonsterArchetype {
    Brute,      // charges straight in and attacks in melee
    Skirmisher, // keeps its distance and uses its ranged attack
    Caster,     // stays behind the other monsters and casts its spell
};

// A 5e Challenge Rating, held in eighths so 1/8, 1/4 and 1/2 are exact: CR 1/4 is 2, CR 2 is 16.
// In monsters.json "cr" is "1/8", "1/4", "1/2" or a whole number ("3" or 3).
struct ChallengeRating {
    int eighths = 1;

    friend constexpr auto operator<=>(ChallengeRating, ChallengeRating) = default;
};

// One monster type from monsters.json. Placed monsters (Entities/Monster.h) refer to it.
struct MonsterDefinition {
    std::string id;   // unique key, e.g. "goblin"
    std::string name; // shown in the log, e.g. "Goblin"
    char glyph = '?'; // drawn on the map
    MonsterStats stats;
    MonsterAttack attack; // melee
    // The monster notices the player within this many squares (counting diagonals as one),
    // and only with a clear line of sight.
    int detectionRadius = 0;
    // Its wander timer is re-rolled in this range after every step. Defaults to the
    // config's monsterWanderIntervalMs when monsters.json leaves it out.
    MillisecondRange wanderIntervalMs{500, 1000};

    // Its tier: a floor at depth d spawns only monsters with CR <= d / 2 (at least 1/8).
    // Optional in monsters.json; defaults to 1/8 (always eligible).
    ChallengeRating challengeRating;
    // Optional ("ai"); defaults to a brute. A skirmisher must have a rangedAttack, a caster a spell.
    MonsterArchetype archetype = MonsterArchetype::Brute;
    // Optional; a cowardly monster flees below MonsterAiSettings::fleeBelowPercent of its HP.
    bool cowardly = false;
    // Optional: a ranged weapon attack (a bow, a sling, thrown javelins).
    std::optional<MonsterAttack> rangedAttack;
    // Optional: an attack-roll spell. Monster spells are plain data attacks (the player's spell
    // system is separate).
    std::optional<MonsterAttack> spell;
    // Optional ("type"): the 5e creature type, e.g. "undead", "beast", "humanoid"; empty when not
    // given. Turn Undead affects only undead.
    std::string creatureType;

    bool isUndead() const { return creatureType == "undead"; }
};

} // namespace dungeon

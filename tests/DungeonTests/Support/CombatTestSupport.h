#pragma once

// Helpers for combat facade tests: a hero with known numbers, and starting a staged fight with
// a known initiative order.

#include "Entities/PlayerCharacter.h"
#include "Support/StagedGame.h"
#include "Support/TestGame.h"

namespace dungeon::test {

// A hero with round numbers: STR 16 (+3), DEX 10 (+0), proficiency +2, 20 HP, AC 16, speed 30,
// and no gear: its natural AC is 16 and its bare hands hit like a 1d8 STR weapon, so tests need
// no item data. A melee attack is d20 + 5 and deals 1d8 + 3. (Equipment tests equip real items.)
inline PlayerCharacter testHero()
{
    PlayerCharacter hero;
    hero.abilities = AbilityScores{16, 10, 14, 10, 10, 10};
    hero.proficiencyBonus = 2;
    hero.maxHitPoints = 20;
    hero.hitPoints = 20;
    hero.unarmouredArmourClass = 16; // + DEX 0
    hero.speed = 30;
    hero.unarmed = Weapon{"Longsword", DiceExpression{1, 8, 0}, Ability::Strength};
    return hero;
}

// Gives the staged fight the test hero, then lets one tick pass so the `monsters` aware monsters
// detect the player, with initiative forced so the player acts first (you roll 20, they roll 1).
inline void startCombatWithPlayerFirst(StagedFight& fight, int monsters = 1)
{
    fight.game.setPlayerCharacter(testHero());
    fight.dice.forceD20(20);
    for (int i = 0; i < monsters; ++i) {
        fight.dice.forceD20(1);
    }
    fight.game.advanceTicks(1);
}

} // namespace dungeon::test

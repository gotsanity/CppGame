#pragma once

#include "World/Position.h"

#include <cstddef>

namespace dungeon {

// A monster placed on the current floor. It belongs to that floor and goes away with it.
struct Monster {
    int id = 0;                 // unique within the run, stable while it lives
    std::size_t definition = 0; // index into ContentSet::monsters
    Position position;
    int hitPoints = 0;
    int maxHitPoints = 0; // its definition's HP plus the depth boost
    // The depth boost (MonsterScalingSettings) it spawned with, on top of its definition.
    int toHitBonus = 0;
    int armourClassBonus = 0;
    // Has it noticed the player? Set on detection; aware monsters take part in combat.
    bool aware = false;
    // Caught by the player's surprise attack: it loses its next (first) turn in the fight.
    bool surprised = false;
    // Turned by Turn Undead: it flees and won't attack for this many more of its turns (5e: one
    // minute, 10 rounds), or until it takes damage. 0: not turned.
    int turnedRounds = 0;
    // Exploration only: ticks left until its next wander step (its own timer).
    int ticksUntilWander = 0;
};

} // namespace dungeon

#pragma once

// Helpers for spell facade tests: real casters made through createCharacter from the `spells`
// fixture (a cleric and a wizard on a 3-level slot table), in staged fights.

#include "Support/StagedGame.h"
#include "Support/TestData.h"

#include <algorithm>
#include <string>
#include <vector>

namespace dungeon::test {

// The spells fixture's classes, spells and items (spell scrolls), with the characters fixture's
// races and the levelling table.
inline StagedOptions spellOptions()
{
    StagedOptions options;
    options.extraFiles = {
        {"classes.json", fixtureFile("spells", "classes.json")},
        {"spells.json", fixtureFile("spells", "spells.json")},
        {"races.json", fixtureFile("characters", "races.json")},
        {"items.json", fixtureFile("spells", "items.json")},
        {"levelling.json", fixtureFile("levelling", "levelling.json")},
    };
    return options;
}

// Rolled so a Human (+1 to all) has DEX 10 (+0), CON 14 (+2), INT 16 (+3), WIS 16 (+3): a level-1
// cleric has 10 HP, spell save DC 13 and +5 to hit with spells (a wizard: 8 HP, the same on INT).
inline const AbilityScores casterRolls{9, 9, 13, 15, 15, 9};

// A goblin that sits still (speed 1 ft: it never gets a square of movement) with 30 HP, AC 12,
// DEX 10, WIS 10: a target that never fights back from a distance.
inline StagedMonster sittingTarget(const std::string& id = "goblin", char glyph = 'g')
{
    StagedMonster monster{id, glyph};
    monster.speed = 1;
    monster.hitPoints = 30;
    return monster;
}

// A staged fight on `rows` with `monsters` (JSON definitions) where the player is a level-1
// `classId` caster.
inline StagedFight casterFight(const std::vector<std::string>& rows, const std::string& monsters,
    const std::string& classId = "cleric")
{
    StagedFight fight = makeStagedFight(rows, monsters, spellOptions());
    fight.game.createCharacter({casterRolls, classId, "human"});
    return fight;
}

// One tick so the aware monsters spot the player, with initiative forced so the player goes
// first (you roll 20, each of the `monsters` rolls 1).
inline void startFightPlayerFirst(StagedFight& fight, int monsters = 1)
{
    fight.dice.forceD20(20);
    for (int i = 0; i < monsters; ++i) {
        fight.dice.forceD20(1);
    }
    fight.game.advanceTicks(1);
}

// Uses left of resource `id` (as the stats panel shows them); -1 if there is no such resource.
inline int usesLeft(const Snapshot& snapshot, const std::string& id)
{
    const auto& resources = snapshot.stats.resources;
    const auto found = std::find_if(resources.begin(), resources.end(), [&](const auto& r) { return r.id == id; });
    return found == resources.end() ? -1 : found->uses;
}

// The resource's maximum; -1 if there is no such resource.
inline int maximumOf(const Snapshot& snapshot, const std::string& id)
{
    const auto& resources = snapshot.stats.resources;
    const auto found = std::find_if(resources.begin(), resources.end(), [&](const auto& r) { return r.id == id; });
    return found == resources.end() ? -1 : found->maximum;
}

// The ids of the spells the casting menu lists.
inline std::vector<std::string> menuSpells(const Snapshot& snapshot)
{
    std::vector<std::string> ids;
    if (snapshot.spellcasting) {
        for (const SpellView& spell : snapshot.spellcasting->spells) {
            ids.push_back(spell.id);
        }
    }
    return ids;
}

inline int monsterHitPoints(const Snapshot& snapshot, int id)
{
    for (const MonsterView& monster : snapshot.monsters) {
        if (monster.id == id) {
            return monster.hitPoints;
        }
    }
    return -1;
}

inline bool logHas(const Game& game, const std::string& text)
{
    const auto& lines = game.messages();
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
}

inline int logCount(const Game& game, const std::string& text)
{
    const auto& lines = game.messages();
    return static_cast<int>(std::count_if(
        lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; }));
}

} // namespace dungeon::test

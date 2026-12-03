#pragma once

// Helpers for magic item tests: a small items.json with one item of every magic-capable kind,
// a properties.json with one property per effect type, and loot.json "magic" sections.

#include "Support/ItemTestSupport.h"

#include <string>

namespace dungeon::test {

// longsword (1d8 slashing), darts (a stackable weapon), leather (light, AC 11), shield (+2),
// cloak, ring, amulet and potion (heals 2d4+2).
inline std::string magicGearItems()
{
    return itemsFile(R"j(
        { "id": "longsword", "name": "Longsword", "glyph": ")", "kind": "weapon", "value": 15,
          "weapon": { "damage": "1d8", "damageType": "slashing" } },
        { "id": "darts", "name": "Dart", "glyph": ")", "kind": "weapon", "stackable": true,
          "weapon": { "damage": "1d4", "properties": ["finesse"] } },
        { "id": "leather", "name": "Leather Armour", "glyph": "[", "kind": "armour",
          "armour": { "category": "light", "baseArmourClass": 11 } },
        { "id": "shield", "name": "Shield", "glyph": "[", "kind": "shield" },
        { "id": "cloak", "name": "Cloak", "glyph": "(", "kind": "cloak" },
        { "id": "ring", "name": "Ring", "glyph": "=", "kind": "ring" },
        { "id": "amulet", "name": "Amulet", "glyph": "\"", "kind": "amulet" },
        )j" + healingPotionJson());
}

// flaming (+1d6 fire on a hit), vampiric (50% of the damage back), swift (+10 ft), warding
// (+1 AC), fireproof (fire resistance), and frost (+1d6 cold, only from depth 5: the rare one).
inline std::string magicPropertiesFile()
{
    return R"({ "properties": [
        { "id": "flaming", "name": "Flaming", "kinds": ["weapon"], "value": 200,
          "effect": { "onHitDamage": { "dice": "1d6", "type": "fire" } } },
        { "id": "vampiric", "name": "Vampiric", "kinds": ["weapon"], "value": 300,
          "effect": { "lifeStealPercent": 50 } },
        { "id": "swift", "name": "Swift", "kinds": ["weapon", "armour", "cloak", "ring", "amulet"],
          "effect": { "speedBonus": 10 } },
        { "id": "warding", "name": "Warding", "kinds": ["cloak", "ring", "amulet"],
          "effect": { "armourClassBonus": 1 } },
        { "id": "fireproof", "name": "Fireproof", "kinds": ["armour", "shield", "cloak", "ring"],
          "effect": { "resistances": ["fire"] } },
        { "id": "frost", "name": "Frost", "kinds": ["weapon"], "minDepth": 5,
          "effect": { "onHitDamage": { "dice": "1d6", "type": "cold" } } }
    ] })";
}

// StagedOptions carrying the magic gear, the properties and (if given) loot.json.
inline StagedOptions withMagic(const std::string& lootJson = {})
{
    StagedOptions options = withItems(magicGearItems(), lootJson);
    options.extraFiles.emplace("properties.json", magicPropertiesFile());
    return options;
}

} // namespace dungeon::test

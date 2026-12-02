#pragma once

#include "Core/RandomSource.h"
#include "Items/Item.h"
#include "Items/ItemDefinition.h"
#include "Items/MagicProperty.h"

#include <string>
#include <vector>

namespace dungeon {

// How magic items roll from `minDepth` down (loot.json "magic": { "bands": [...] }). The band
// with the largest minDepth <= the depth applies; above the first band nothing is magic.
//   chancePercent: chance that an item that can be magic is (0-100);
//   enhancementWeights[n]: relative weight of +n (at most 4 entries: +0..+3, the cap);
//   propertyCountWeights[n]: relative weight of carrying n properties.
// Deeper bands give better odds of a high +N and of more properties; which properties can roll
// is gated by each property's own minDepth (rarer ones come deeper).
struct MagicBand {
    int minDepth = 1;
    int chancePercent = 0;
    std::vector<int> enhancementWeights;   // index = +N
    std::vector<int> propertyCountWeights; // index = how many properties
};

struct MagicLoot {
    int valuePerEnhancement = 0; // gold each +1 adds to an item's price
    std::vector<MagicBand> bands; // ascending minDepth

    // The band for `depth`, or nullptr.
    const MagicBand* bandFor(int depth) const;
};

// A magic item spelled out by ids, for staging (Game::giveItem / placeItem): its +N and the ids
// of its properties (properties.json).
struct ItemMagic {
    int enhancement = 0;
    std::vector<std::string> properties;
};

// Can this kind of item carry magic at all (weapons, armour, shields, cloaks, amulets, rings)?
bool canBeMagic(ItemKind kind);
// Can it carry a +N (weapons, armour, shields)?
bool canBeEnhanced(ItemKind kind);

// Why `item` (an item of `definition`) is not a valid magic item ("" when it is): +N outside
// 0..Item::maxEnhancement, +N on a kind that can't take one, a property this kind can't carry,
// or the same property twice. `properties` is ContentSet::properties.
std::string magicProblem(
    const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties);

// Rolls magic onto `item` (a freshly dropped or stocked item of `definition`) for `depth`, from
// the band for that depth. Draws, in this order (so tests can force each one):
//   1. a d100 (uniformInt(1, 100)) against chancePercent, if it is between 1 and 99 (0: never
//      magic, no draw; 100: always, no draw);
//   2. for weapons, armour and shields: uniformInt(1, total enhancement weight) picks the +N;
//   3. uniformInt(1, total property-count weight) picks how many properties;
//   4. per property: uniformInt(1, total weight of the eligible properties left) picks one
//      (eligible: allowed on the kind, minDepth <= depth; in properties.json order; no repeats).
// No draws at all for an item that can't be magic or a depth without a band.
void rollMagic(Item& item, const ItemDefinition& definition, const MagicLoot& magic,
    const std::vector<PropertyDefinition>& properties, int depth, RandomSource& random);

// The name shown everywhere: "Longsword +1 (Flaming, Vampiric)"; a mundane item's plain name.
std::string itemName(const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties);

// Every magic effect in words, e.g. "+1 to hit and damage; Flaming: +1d6 fire damage on a hit".
// Empty for a mundane item.
std::string itemDescription(
    const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties);

// The price of one: the definition's value + valuePerEnhancement per +1 + each property's value.
int itemValue(const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties,
    const MagicLoot& magic);

} // namespace dungeon

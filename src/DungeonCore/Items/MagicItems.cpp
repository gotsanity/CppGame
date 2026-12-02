#include "Items/MagicItems.h"

#include <algorithm>
#include <numeric>

namespace dungeon {

namespace {

// Picks an index into `weights` with one uniformInt(1, total) draw. Zero weights never win.
std::size_t pickWeighted(const std::vector<int>& weights, RandomSource& random)
{
    const int total = std::accumulate(weights.begin(), weights.end(), 0);
    int pick = random.uniformInt(1, total);
    for (std::size_t i = 0; i < weights.size(); ++i) {
        pick -= weights[i];
        if (pick <= 0) {
            return i;
        }
    }
    return weights.size() - 1;
}

} // namespace

const MagicBand* MagicLoot::bandFor(int depth) const
{
    const MagicBand* found = nullptr;
    for (const MagicBand& band : bands) {
        if (band.minDepth <= depth && (found == nullptr || band.minDepth > found->minDepth)) {
            found = &band;
        }
    }
    return found;
}

bool canBeMagic(ItemKind kind)
{
    switch (kind) {
    case ItemKind::Weapon:
    case ItemKind::Armour:
    case ItemKind::Shield:
    case ItemKind::Cloak:
    case ItemKind::Amulet:
    case ItemKind::Ring: return true;
    default: return false;
    }
}

bool canBeEnhanced(ItemKind kind)
{
    return kind == ItemKind::Weapon || kind == ItemKind::Armour || kind == ItemKind::Shield;
}

std::string magicProblem(
    const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties)
{
    if (item.enhancement < 0 || item.enhancement > Item::maxEnhancement) {
        return "+" + std::to_string(item.enhancement) + " is outside +0..+" + std::to_string(Item::maxEnhancement)
            + " (magic bonuses are capped at +" + std::to_string(Item::maxEnhancement) + ")";
    }
    if (item.enhancement > 0 && !canBeEnhanced(definition.kind)) {
        return "a " + std::string{nameOf(definition.kind)} + " can't have a +N bonus";
    }
    for (std::size_t i = 0; i < item.properties.size(); ++i) {
        const std::size_t index = item.properties[i];
        if (index >= properties.size()) {
            return "unknown property";
        }
        if (!properties[index].allowedOn(definition.kind)) {
            return "a " + std::string{nameOf(definition.kind)} + " can't be " + properties[index].name;
        }
        if (std::count(item.properties.begin(), item.properties.end(), index) > 1) {
            return properties[index].name + " is listed twice";
        }
    }
    return {};
}

void rollMagic(Item& item, const ItemDefinition& definition, const MagicLoot& magic,
    const std::vector<PropertyDefinition>& properties, int depth, RandomSource& random)
{
    const MagicBand* band = magic.bandFor(depth);
    if (band == nullptr || !canBeMagic(definition.kind) || band->chancePercent <= 0) {
        return;
    }
    if (band->chancePercent < 100 && random.uniformInt(1, 100) > band->chancePercent) {
        return;
    }
    if (canBeEnhanced(definition.kind) && !band->enhancementWeights.empty()) {
        item.enhancement = std::min(Item::maxEnhancement, static_cast<int>(pickWeighted(band->enhancementWeights, random)));
    }
    std::size_t count = 0;
    if (!band->propertyCountWeights.empty()) {
        count = pickWeighted(band->propertyCountWeights, random);
    }
    std::vector<std::size_t> eligible;
    for (std::size_t i = 0; i < properties.size(); ++i) {
        if (properties[i].allowedOn(definition.kind) && properties[i].minDepth <= depth) {
            eligible.push_back(i);
        }
    }
    for (std::size_t n = 0; n < count && !eligible.empty(); ++n) {
        std::vector<int> weights;
        for (const std::size_t index : eligible) {
            weights.push_back(properties[index].weight);
        }
        const std::size_t picked = pickWeighted(weights, random);
        item.properties.push_back(eligible[picked]);
        eligible.erase(eligible.begin() + static_cast<std::ptrdiff_t>(picked));
    }
    std::sort(item.properties.begin(), item.properties.end());
}

std::string itemName(const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties)
{
    std::string name = definition.name;
    if (item.enhancement > 0) {
        name += " +" + std::to_string(item.enhancement);
    }
    if (!item.properties.empty()) {
        name += " (";
        for (std::size_t i = 0; i < item.properties.size(); ++i) {
            name += (i == 0 ? "" : ", ") + properties[item.properties[i]].name;
        }
        name += ")";
    }
    return name;
}

std::string itemDescription(
    const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties)
{
    std::string text;
    if (item.enhancement > 0) {
        const std::string bonus = "+" + std::to_string(item.enhancement);
        text = definition.kind == ItemKind::Weapon ? bonus + " to hit and damage" : bonus + " AC";
    }
    for (const std::size_t index : item.properties) {
        text += (text.empty() ? "" : "; ") + properties[index].name + ": " + describeEffect(properties[index].effect);
    }
    return text;
}

int itemValue(const Item& item, const ItemDefinition& definition, const std::vector<PropertyDefinition>& properties,
    const MagicLoot& magic)
{
    int value = definition.value + item.enhancement * magic.valuePerEnhancement;
    for (const std::size_t index : item.properties) {
        value += properties[index].value;
    }
    return value;
}

} // namespace dungeon

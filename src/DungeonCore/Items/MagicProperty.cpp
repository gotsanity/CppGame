#include "Items/MagicProperty.h"

#include <algorithm>

namespace dungeon {

bool PropertyDefinition::allowedOn(ItemKind kind) const
{
    return std::find(kinds.begin(), kinds.end(), kind) != kinds.end();
}

std::string describeEffect(const PropertyEffect& effect)
{
    std::vector<std::string> parts;
    if (effect.onHitDamage) {
        parts.push_back("+" + toString(effect.onHitDamage->dice) + " " + std::string{toString(effect.onHitDamage->type)}
            + " damage on a hit");
    }
    if (effect.lifeStealPercent > 0) {
        parts.push_back("you regain " + std::to_string(effect.lifeStealPercent) + "% of the damage it deals");
    }
    if (effect.speedBonus != 0) {
        parts.push_back("+" + std::to_string(effect.speedBonus) + " ft speed in combat");
    }
    if (effect.armourClassBonus != 0) {
        parts.push_back("+" + std::to_string(effect.armourClassBonus) + " AC");
    }
    for (const DamageType type : effect.resistances) {
        parts.push_back("resistance to " + std::string{toString(type)});
    }
    std::string text;
    for (const std::string& part : parts) {
        text += (text.empty() ? "" : ", ") + part;
    }
    return text;
}

} // namespace dungeon

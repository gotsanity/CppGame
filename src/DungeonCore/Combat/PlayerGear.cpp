#include "Combat/PlayerGear.h"

#include "Combat/TurnBudget.h"
#include "Core/Abilities.h"

#include <algorithm>

namespace dungeon {

namespace {

constexpr int mediumArmourDexterityCap = 2;

const ItemDefinition* equipped(
    const PlayerCharacter& character, const std::vector<ItemDefinition>& items, EquipmentSlot slot)
{
    const std::optional<Item>& item = character.equipment.in(slot);
    return item ? &items[item->definition] : nullptr;
}

bool isLightMeleeWeapon(const ItemDefinition* item)
{
    return item != nullptr && item->weapon && item->weapon->light && !item->weapon->ranged;
}

// The +N on what is in `slot` (0 when it is empty).
int enhancementIn(const PlayerCharacter& character, EquipmentSlot slot)
{
    const std::optional<Item>& item = character.equipment.in(slot);
    return item ? item->enhancement : 0;
}

// Calls `use` with the effect of every magic property on every equipped item.
template <typename Use>
void forEachEquippedEffect(
    const PlayerCharacter& character, const std::vector<PropertyDefinition>& properties, Use use)
{
    for (const std::optional<Item>& item : character.equipment.slots) {
        if (!item) {
            continue;
        }
        for (const std::size_t property : item->properties) {
            if (property < properties.size()) {
                use(properties[property].effect);
            }
        }
    }
}

} // namespace

int playerSpeed(const PlayerCharacter& character, const std::vector<PropertyDefinition>& properties)
{
    int speed = character.speed;
    forEachEquippedEffect(character, properties, [&](const PropertyEffect& effect) { speed += effect.speedBonus; });
    return speed;
}

std::vector<DamageType> playerResistances(
    const PlayerCharacter& character, const std::vector<PropertyDefinition>& properties)
{
    std::vector<DamageType> resistances = character.trait.resistances;
    forEachEquippedEffect(character, properties, [&](const PropertyEffect& effect) {
        resistances.insert(resistances.end(), effect.resistances.begin(), effect.resistances.end());
    });
    return resistances;
}

int playerArmourClass(const PlayerCharacter& character, const std::vector<ItemDefinition>& items,
    const std::vector<PropertyDefinition>& properties)
{
    const int dexterity = abilityModifier(character.abilities, Ability::Dexterity);
    int armourClass = character.unarmouredArmourClass + dexterity;
    if (const ItemDefinition* armour = equipped(character, items, EquipmentSlot::Armour); armour && armour->armour) {
        const ArmourStats& stats = *armour->armour;
        switch (stats.category) {
        case ArmourCategory::Light: armourClass = stats.armourClass + dexterity; break;
        case ArmourCategory::Medium:
            armourClass = stats.armourClass + std::min(dexterity, mediumArmourDexterityCap);
            break;
        case ArmourCategory::Heavy: armourClass = stats.armourClass; break;
        case ArmourCategory::Shield: break;
        }
        armourClass += enhancementIn(character, EquipmentSlot::Armour);
    }
    if (const ItemDefinition* shield = equipped(character, items, EquipmentSlot::OffHand);
        shield && shield->armour && shield->armour->category == ArmourCategory::Shield) {
        armourClass += shield->armour->armourClass + enhancementIn(character, EquipmentSlot::OffHand);
    }
    forEachEquippedEffect(
        character, properties, [&](const PropertyEffect& effect) { armourClass += effect.armourClassBonus; });
    return armourClass;
}

PlayerWeaponAttack playerWeaponAttack(const PlayerCharacter& character, const std::vector<ItemDefinition>& items,
    Hand hand, const std::vector<PropertyDefinition>& properties)
{
    const AbilityScores& scores = character.abilities;
    const ItemDefinition* weapon =
        equipped(character, items, hand == Hand::Main ? EquipmentSlot::MainHand : EquipmentSlot::OffHand);

    PlayerWeaponAttack attack;
    int modifier = 0;
    DiceExpression damage;
    if (weapon == nullptr || !weapon->weapon) {
        attack.weaponName = character.unarmed.name;
        damage = character.unarmed.damage;
        modifier = abilityModifier(scores, character.unarmed.ability);
    }
    else {
        const WeaponStats& stats = *weapon->weapon;
        attack.weaponName = weapon->name;
        damage = stats.damage;
        const int strength = abilityModifier(scores, Ability::Strength);
        const int dexterity = abilityModifier(scores, Ability::Dexterity);
        modifier = stats.ranged ? dexterity : stats.finesse ? std::max(strength, dexterity) : strength;
        if (stats.versatile && hand == Hand::Main && !character.equipment.in(EquipmentSlot::OffHand)) {
            damage = *stats.versatile;
        }
        if (stats.reach) {
            attack.reach = 2;
        }
        if (stats.ranged) {
            attack.ranged = true;
            attack.reach = std::max(1, stats.ranged->rangeFeet / TurnBudget::feetPerSquare);
            attack.ammoItem = stats.ranged->ammoItem;
            attack.ammoName = items[stats.ranged->ammoItem].name;
        }
        attack.profile.disadvantage = stats.heavy && character.small;
    }
    // A magic weapon: its +N to hit and damage, and the properties that act on a hit.
    int enhancement = 0;
    if (weapon != nullptr && weapon->weapon) {
        const Item& item = *character.equipment.in(hand == Hand::Main ? EquipmentSlot::MainHand : EquipmentSlot::OffHand);
        enhancement = item.enhancement;
        for (const std::size_t index : item.properties) {
            if (index >= properties.size()) {
                continue;
            }
            const PropertyDefinition& property = properties[index];
            if (property.effect.onHitDamage) {
                attack.onHitDamage.push_back({property.name, *property.effect.onHitDamage});
            }
            attack.lifeStealPercent += property.effect.lifeStealPercent;
        }
    }
    attack.profile.attackBonus = modifier + character.proficiencyBonus + enhancement;
    attack.profile.rerollNaturalOnes = character.trait.rerollNaturalOnes; // Halfling Lucky
    // Two-weapon fighting: the off hand adds no positive modifier to damage (a negative one counts).
    damage.modifier += (hand == Hand::Off ? std::min(modifier, 0) : modifier) + enhancement;
    attack.profile.damage = damage;
    return attack;
}

std::string offHandAttackProblem(const PlayerCharacter& character, const std::vector<ItemDefinition>& items)
{
    if (!isLightMeleeWeapon(equipped(character, items, EquipmentSlot::OffHand))
        || !isLightMeleeWeapon(equipped(character, items, EquipmentSlot::MainHand))) {
        return "You need a light melee weapon in each hand to attack with your off hand.";
    }
    return {};
}

} // namespace dungeon

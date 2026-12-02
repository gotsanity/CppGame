#include "Combat/PlayerGear.h"

#include "Combat/TurnBudget.h"
#include "Core/Abilities.h"
#include "Entities/FightingStyle.h"

#include <algorithm>

namespace dungeon {

namespace {

constexpr int mediumArmourDexterityCap = 2;
// Fighting Style bonuses (Entities/FightingStyle.h).
constexpr int defenseBonus = 1;
constexpr int duelingDamageBonus = 2;
constexpr int archeryAttackBonus = 2;
constexpr int greatWeaponRerollAtOrBelow = 2;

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

// The chosen Fighting Style's effect on an attack with weapon `stats` in `hand` (Entities/
// FightingStyle.h): Archery +2 to hit with a ranged weapon; Dueling +2 damage with a melee weapon
// in the main hand and no weapon in the off hand (a shield is fine), not held in two hands;
// Great Weapon Fighting rerolls 1s and 2s on the damage dice of a melee weapon held in two hands
// (two-handed, or versatile with the off hand empty).
void applyFightingStyle(const PlayerCharacter& character, const ItemDefinition* offHand, const WeaponStats& stats,
    Hand hand, DiceExpression& damage, AttackProfile& profile)
{
    if (stats.ranged) {
        if (character.hasFeature(fighting_style::archery)) {
            profile.attackBonus += archeryAttackBonus;
        }
        return;
    }
    if (hand != Hand::Main) {
        return;
    }
    const bool twoHands = stats.twoHanded || (stats.versatile && offHand == nullptr);
    if (twoHands) {
        if (character.hasFeature(fighting_style::greatWeapon)) {
            profile.rerollDamageDiceAtOrBelow = greatWeaponRerollAtOrBelow;
        }
        return;
    }
    const bool offHandWeapon = offHand != nullptr && offHand->weapon.has_value();
    if (!offHandWeapon && character.hasFeature(fighting_style::dueling)) {
        damage.modifier += duelingDamageBonus;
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
        if (stats.category != ArmourCategory::Shield && character.hasFeature(fighting_style::defense)) {
            armourClass += defenseBonus; // Fighting Style: Defense
        }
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
        attack.finesse = stats.finesse;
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
        applyFightingStyle(
            character, equipped(character, items, EquipmentSlot::OffHand), stats, hand, damage, attack.profile);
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
    attack.profile.attackBonus += modifier + character.proficiencyBonus + enhancement;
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

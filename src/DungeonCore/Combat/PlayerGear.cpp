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

} // namespace

int playerArmourClass(const PlayerCharacter& character, const std::vector<ItemDefinition>& items)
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
    }
    if (const ItemDefinition* shield = equipped(character, items, EquipmentSlot::OffHand);
        shield && shield->armour && shield->armour->category == ArmourCategory::Shield) {
        armourClass += shield->armour->armourClass;
    }
    return armourClass;
}

PlayerWeaponAttack playerWeaponAttack(
    const PlayerCharacter& character, const std::vector<ItemDefinition>& items, Hand hand)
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
    }
    attack.profile.attackBonus = modifier + character.proficiencyBonus;
    attack.profile.rerollNaturalOnes = character.trait.rerollNaturalOnes; // Halfling Lucky
    // Two-weapon fighting: the off hand adds no positive modifier to damage (a negative one counts).
    damage.modifier += hand == Hand::Off ? std::min(modifier, 0) : modifier;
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

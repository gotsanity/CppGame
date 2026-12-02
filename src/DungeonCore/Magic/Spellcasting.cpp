#include "Magic/Spellcasting.h"

#include <algorithm>
#include <cctype>

namespace dungeon {

std::string spellSlotId(int level)
{
    return "spell_slot_" + std::to_string(level);
}

std::string ordinal(int number)
{
    const int lastTwo = number % 100;
    const char* suffix = "th";
    if (lastTwo < 11 || lastTwo > 13) {
        switch (number % 10) {
        case 1: suffix = "st"; break;
        case 2: suffix = "nd"; break;
        case 3: suffix = "rd"; break;
        default: break;
        }
    }
    return std::to_string(number) + suffix;
}

SpellSlots spellSlotsAt(const ClassSpellcasting& spellcasting, int classLevel, int extraSlotEveryLevels)
{
    SpellSlots slots{};
    const auto& table = spellcasting.slotTable;
    if (table.empty() || classLevel < 1) {
        return slots;
    }
    const int topLevel = static_cast<int>(table.size());
    slots = table[static_cast<std::size_t>(std::min(classLevel, topLevel) - 1)];
    if (classLevel > topLevel && extraSlotEveryLevels > 0) {
        const int extras = (classLevel - topLevel) / extraSlotEveryLevels;
        for (int i = 0; i < extras; ++i) {
            slots[static_cast<std::size_t>(i % maxSpellLevel)] += 1;
        }
    }
    return slots;
}

std::vector<SpellSlotGain> updateClassResources(PlayerCharacter& character, int extraSlotEveryLevels)
{
    std::vector<SpellSlotGain> gains;
    if (character.spellcasting) {
        const SpellSlots slots = spellSlotsAt(*character.spellcasting, character.level, extraSlotEveryLevels);
        for (int level = 1; level <= maxSpellLevel; ++level) {
            const int count = slots[static_cast<std::size_t>(level - 1)];
            const std::string id = spellSlotId(level);
            const LimitedResource* existing = character.resources.find(id);
            const int before = existing == nullptr ? 0 : existing->maximum;
            if (count == before) {
                continue;
            }
            character.resources.grant(id, ordinal(level) + "-level slots", count, Recharge::LongRest);
            if (count > before) {
                gains.push_back(SpellSlotGain{level, count - before});
            }
        }
    }
    if (character.hasFeature(channelDivinityId)) {
        const int uses = character.level >= 18 ? 3 : character.level >= 6 ? 2 : 1;
        character.resources.grant(channelDivinityId, "Channel Divinity", uses, Recharge::ShortRest);
    }
    if (character.hasFeature(arcaneRecoveryId) && !character.resources.has(arcaneRecoveryId)) {
        character.resources.grant(arcaneRecoveryId, "Arcane Recovery", 1, Recharge::LongRest);
    }
    return gains;
}

bool keepsSpellbook(const PlayerCharacter& character)
{
    return character.spellcasting && character.spellcasting->spellList == SpellList::Known;
}

std::optional<std::string> copyRefusal(const PlayerCharacter& character, const SpellDefinition& spell)
{
    if (std::find(spell.classes.begin(), spell.classes.end(), character.classId) == spell.classes.end()) {
        std::string className = character.className;
        std::transform(className.begin(), className.end(), className.begin(),
            [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
        return spell.name + " is not a " + className + " spell: you can't copy it.";
    }
    if (std::find(character.knownSpells.begin(), character.knownSpells.end(), spell.id) != character.knownSpells.end()) {
        return spell.name + " is already in your spellbook.";
    }
    if (spell.level > highestSlotLevel(character)) {
        const std::string level = ordinal(spell.level);
        return spell.name + " is a " + level + "-level spell: you can't copy it until you have " + level
            + "-level slots.";
    }
    return std::nullopt;
}

std::vector<SpellSlotGain> useArcaneRecovery(PlayerCharacter& character)
{
    constexpr int highestRecoverableLevel = 5; // 5e: none of 6th level or higher
    std::vector<SpellSlotGain> recovered;
    if (character.resources.usesLeft(arcaneRecoveryId) < 1) {
        return recovered;
    }
    int budget = (character.level + 1) / 2;
    for (int level = std::min(highestRecoverableLevel, budget); level >= 1; --level) {
        const LimitedResource* slots = character.resources.find(spellSlotId(level));
        if (slots == nullptr) {
            continue;
        }
        const int expended = slots->maximum - slots->uses;
        const int count = std::min(expended, budget / level);
        if (count > 0) {
            character.resources.restore(spellSlotId(level), count);
            budget -= count * level;
            recovered.push_back(SpellSlotGain{level, count});
        }
    }
    if (!recovered.empty()) {
        character.resources.spend(arcaneRecoveryId);
    }
    return recovered;
}

std::string describeRecoveredSlots(const std::vector<SpellSlotGain>& recovered)
{
    std::string text;
    for (std::size_t i = 0; i < recovered.size(); ++i) {
        const SpellSlotGain& gain = recovered[i];
        if (i > 0) {
            text += i + 1 == recovered.size() ? " and " : ", ";
        }
        text += std::to_string(gain.count) + " " + ordinal(gain.slotLevel) + "-level slot" + (gain.count == 1 ? "" : "s");
    }
    return text;
}

std::string describeSlotGains(const std::vector<SpellSlotGain>& gains)
{
    std::string text;
    for (const SpellSlotGain& gain : gains) {
        text += (text.empty() ? "+" : ", +") + std::to_string(gain.count) + " " + ordinal(gain.slotLevel)
            + "-level slot" + (gain.count == 1 ? "" : "s");
    }
    return text;
}

int highestSlotLevel(const PlayerCharacter& character)
{
    for (int level = maxSpellLevel; level >= 1; --level) {
        const LimitedResource* slots = character.resources.find(spellSlotId(level));
        if (slots != nullptr && slots->maximum > 0) {
            return level;
        }
    }
    return 0;
}

std::optional<int> slotToSpend(const PlayerCharacter& character, int spellLevel)
{
    for (int level = std::max(1, spellLevel); level <= maxSpellLevel; ++level) {
        if (character.resources.usesLeft(spellSlotId(level)) > 0) {
            return level;
        }
    }
    return std::nullopt;
}

int spellcastingModifier(const PlayerCharacter& character)
{
    return character.spellcasting ? abilityModifier(character.abilities, character.spellcasting->ability) : 0;
}

int spellSaveDc(const PlayerCharacter& character)
{
    return 8 + character.proficiencyBonus + spellcastingModifier(character);
}

int spellAttackBonus(const PlayerCharacter& character)
{
    return character.proficiencyBonus + spellcastingModifier(character);
}

std::vector<std::size_t> castableSpells(const PlayerCharacter& character, std::span<const SpellDefinition> spells)
{
    std::vector<std::size_t> castable;
    if (!character.spellcasting) {
        return castable;
    }
    const int highest = highestSlotLevel(character);
    for (std::size_t i = 0; i < spells.size(); ++i) {
        const SpellDefinition& spell = spells[i];
        if (spell.level > highest) {
            continue;
        }
        const bool available = character.spellcasting->spellList == SpellList::WholeClassList
            ? std::find(spell.classes.begin(), spell.classes.end(), character.classId) != spell.classes.end()
            : std::find(character.knownSpells.begin(), character.knownSpells.end(), spell.id)
                != character.knownSpells.end();
        if (available) {
            castable.push_back(i);
        }
    }
    return castable;
}

DiceExpression spellDice(const SpellDefinition& spell, const PlayerCharacter& caster)
{
    DiceExpression dice = spell.dice;
    if (spell.scalesWithLevel) {
        const int multiple = 1 + (caster.level >= 5 ? 1 : 0) + (caster.level >= 11 ? 1 : 0) + (caster.level >= 17 ? 1 : 0);
        dice.count *= multiple;
    }
    if (spell.addAbilityModifier) {
        dice.modifier += spellcastingModifier(caster);
    }
    return dice;
}

} // namespace dungeon

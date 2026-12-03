#pragma once

#include "Core/Dice.h"
#include "Data/SpellDefinition.h"
#include "Entities/PlayerCharacter.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dungeon {

// The player's spellcasting rules (5e): slots, which spells a character can cast, the save DC
// and attack bonus, and cantrip scaling. Spell slots and Channel Divinity are resources in
// PlayerCharacter::resources (Entities/LimitedResource.h), so rests refill them.

// The resource id of the slots of `level` (1..9): "spell_slot_1" ... "spell_slot_9" (long rest).
std::string spellSlotId(int level);
// The resource id of Channel Divinity (Turn Undead): a short-rest resource.
inline constexpr const char* channelDivinityId = "channel_divinity";

// The slots a caster with `spellcasting` has at `classLevel`. Within the table, its row; past
// it, the top row plus one extra slot every `extraSlotEveryLevels` levels (0: none), the extras
// going to 1st, 2nd, ... 9th level and round again.
SpellSlots spellSlotsAt(const ClassSpellcasting& spellcasting, int classLevel, int extraSlotEveryLevels);

// More slots of one level, for the level-up message.
struct SpellSlotGain {
    int slotLevel = 1;
    int count = 0;
};

// Brings the character's class resources up to its level: spell slots (granted through the
// resource pool, so new slots arrive full), Channel Divinity uses (with the "channel_divinity"
// feature: 1, 2 from level 6, 3 from level 18) and Arcane Recovery (with the "arcane_recovery"
// feature: once per long rest). Returns the slots gained.
// Call it at creation and after every level-up.
std::vector<SpellSlotGain> updateClassResources(PlayerCharacter& character, int extraSlotEveryLevels);

// "+1 1st-level slot, +2 2nd-level slots"; empty for no gains.
std::string describeSlotGains(const std::vector<SpellSlotGain>& gains);

// "1st", "2nd", "3rd", "4th", ...
std::string ordinal(int number);

// The highest level the character has slots of (by maximum, spent or not); 0 for none.
int highestSlotLevel(const PlayerCharacter& character);

// The lowest slot level, at least `spellLevel`, with a slot left; nullopt if none.
std::optional<int> slotToSpend(const PlayerCharacter& character, int spellLevel);

// The spellcasting ability modifier (0 for a non-caster); the spell save DC (8 + proficiency +
// modifier) and the spell attack bonus (proficiency + modifier).
int spellcastingModifier(const PlayerCharacter& character);
int spellSaveDc(const PlayerCharacter& character);
int spellAttackBonus(const PlayerCharacter& character);

// THE list of what the character can cast (indices into `spells`, in data order): cantrips and
// spells of a level it has slots for, taken from its class list (Cleric: SpellList::
// WholeClassList) or from PlayerCharacter::knownSpells (Wizard: SpellList::Known, the spellbook).
// Empty for a non-caster.
std::vector<std::size_t> castableSpells(const PlayerCharacter& character, std::span<const SpellDefinition> spells);

// --- The Wizard's spellbook and Arcane Recovery ---------------------------------------------------

// The resource id of Arcane Recovery: once per long rest (granted with the "arcane_recovery" feature).
inline constexpr const char* arcaneRecoveryId = "arcane_recovery";

// True for a caster that learns spells into a spellbook (SpellList::Known: the Wizard).
bool keepsSpellbook(const PlayerCharacter& character);

// Why a spellbook keeper can't copy `spell` from a scroll now, or nullopt if it can: the spell
// must be on its class list, not already in the spellbook, and of a level it has slots for (5e:
// you can't copy what you can't cast; cantrips are always fine).
std::optional<std::string> copyRefusal(const PlayerCharacter& character, const SpellDefinition& spell);

// Arcane Recovery (5e), used during a short rest: if the character has a use left and expended
// slots below 6th level, it spends the use and recovers slots whose levels add up to at most
// ceil(class level / 2). The slots are chosen automatically, highest level first (each level
// as many times as fit), so the most valuable slots come back. Returns what was recovered;
// empty (and the use is kept) when nothing could be.
std::vector<SpellSlotGain> useArcaneRecovery(PlayerCharacter& character);

// "1 2nd-level slot and 2 1st-level slots".
std::string describeRecoveredSlots(const std::vector<SpellSlotGain>& recovered);

// The spell's dice for `caster`: a scaling cantrip has 2x its dice at level 5, 3x at 11, 4x at
// 17; the spellcasting modifier is added when the spell says so.
DiceExpression spellDice(const SpellDefinition& spell, const PlayerCharacter& caster);

} // namespace dungeon

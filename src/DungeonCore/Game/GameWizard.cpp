// Game's Wizard side: copying spell scrolls into the spellbook, and Arcane Recovery on a short
// rest. The rules (what can be copied, which slots come back) are in Magic/Spellcasting.h.
//
// Choices:
// - Only a spellbook caster (the Wizard) can use a scroll, and using it means copying the spell.
//   Anyone else "can't make sense of" it and keeps it (it still sells).
// - Copying is refused in combat (5e: it takes hours), costing nothing; out of combat it is free.
// - A refused copy keeps the scroll; a successful one uses up one scroll of the stack.

#include "Game/Game.h"

#include "Magic/Spellcasting.h"

#include <string>

namespace dungeon {

void Game::readScroll(int slot)
{
    const ItemDefinition& definition = content_.items[inventory_.at(slot).definition];
    const SpellDefinition& spell = content_.spells[*definition.spell];
    if (!keepsSpellbook(character_)) {
        log_.add("You can't make sense of the " + definition.name + ".");
        return;
    }
    if (mode_ == GameMode::Combat) {
        log_.add("You can't copy a spell in the middle of a fight.");
        return;
    }
    if (const std::optional<std::string> refusal = copyRefusal(character_, spell)) {
        log_.add(*refusal);
        return;
    }
    inventory_.take(slot, 1);
    character_.knownSpells.push_back(spell.id);
    log_.add("You copy " + spell.name + " into your spellbook. The " + definition.name + " crumbles to dust.");
}

void Game::arcaneRecovery()
{
    const std::vector<SpellSlotGain> recovered = useArcaneRecovery(character_);
    if (!recovered.empty()) {
        log_.add("Arcane Recovery: you regain " + describeRecoveredSlots(recovered) + ".");
    }
}

} // namespace dungeon

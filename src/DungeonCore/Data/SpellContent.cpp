#include "Data/SpellContent.h"

#include <algorithm>
#include <utility>

namespace dungeon {

namespace {

constexpr int feetPerSquare = 5;
constexpr int highestV1SpellLevel = 3;

Ability abilityNamed(const JsonFields& fields, std::string_view key)
{
    const std::string name = fields.requiredString(key);
    constexpr std::pair<const char*, Ability> names[]{
        {"str", Ability::Strength}, {"dex", Ability::Dexterity}, {"con", Ability::Constitution},
        {"int", Ability::Intelligence}, {"wis", Ability::Wisdom}, {"cha", Ability::Charisma},
    };
    for (const auto& [text, ability] : names) {
        if (name == text) {
            return ability;
        }
    }
    fields.fail(key, "expected an ability (str, dex, con, int, wis or cha), got \"" + name + "\"");
}

// One of `choices` (the string field `key`), as its index.
std::size_t choiceOf(const JsonFields& fields, std::string_view key, std::initializer_list<const char*> choices)
{
    const std::string value = fields.requiredString(key);
    std::size_t index = 0;
    std::string expected;
    for (const char* choice : choices) {
        if (value == choice) {
            return index;
        }
        expected += (expected.empty() ? "\"" : ", \"") + std::string{choice} + "\"";
        ++index;
    }
    fields.fail(key, "expected one of " + expected + ", got \"" + value + "\"");
}

std::vector<SpellSlots> parseSlotTable(const JsonFields& tables, const std::string& name)
{
    std::vector<SpellSlots> rows;
    for (const JsonFields& row : tables.requiredObjectArray(name)) {
        const int level = row.requiredPositiveInt("level");
        if (level != static_cast<int>(rows.size()) + 1) {
            row.fail("level", "expected level " + std::to_string(rows.size() + 1) + " (rows go 1, 2, 3, ... in order)");
        }
        const std::vector<int> counts = row.requiredIntArray("slots");
        if (counts.size() > static_cast<std::size_t>(maxSpellLevel)) {
            row.fail("slots", "has more than " + std::to_string(maxSpellLevel) + " spell levels");
        }
        SpellSlots slots{};
        for (std::size_t i = 0; i < counts.size(); ++i) {
            if (counts[i] < 0) {
                row.fail("slots", "must not be negative");
            }
            slots[i] = counts[i];
        }
        rows.push_back(slots);
    }
    if (rows.empty()) {
        tables.fail(name, "needs at least one level");
    }
    return rows;
}

SpellDefinition parseSpell(const JsonFields& fields)
{
    SpellDefinition spell;
    spell.id = fields.requiredString("id");
    spell.name = fields.requiredString("name");
    spell.level = fields.requiredInt("level");
    if (spell.level < 0 || spell.level > highestV1SpellLevel) {
        fields.fail("level", "must be 0 (a cantrip) to " + std::to_string(highestV1SpellLevel) + ", got "
                + std::to_string(spell.level));
    }
    spell.classes = fields.requiredStringArray("classes");
    if (fields.has("castingTime")) {
        spell.castingTime = choiceOf(fields, "castingTime", {"action", "bonusAction"}) == 0 ? CastingTime::Action
                                                                                             : CastingTime::BonusAction;
    }
    if (fields.has("target")) {
        spell.target = choiceOf(fields, "target", {"creature", "self"}) == 0 ? SpellTarget::Creature : SpellTarget::Self;
    }
    if (spell.target == SpellTarget::Creature) {
        const int feet = fields.requiredPositiveInt("range");
        if (feet % feetPerSquare != 0) {
            fields.fail("range", "must be a multiple of 5 feet, got " + std::to_string(feet));
        }
        spell.range = feet / feetPerSquare;
    }
    else {
        spell.range = 0;
    }
    if (fields.has("area")) {
        spell.areaRadius = choiceOf(fields, "area", {"none", "3x3"}) == 0 ? 0 : 1;
    }

    constexpr SpellResolution resolutions[]{
        SpellResolution::AttackRoll, SpellResolution::SavingThrow, SpellResolution::Automatic};
    spell.resolution = resolutions[choiceOf(fields, "resolution", {"attack", "save", "automatic"})];
    if (spell.resolution == SpellResolution::SavingThrow) {
        const JsonFields save = fields.requiredObject("save");
        spell.saveAbility = abilityNamed(save, "ability");
        spell.halfOnSave = choiceOf(save, "onSuccess", {"half", "none"}) == 0;
    }
    spell.healing = choiceOf(fields, "effect", {"damage", "healing"}) == 1;
    spell.dice = fields.requiredDice("dice");
    if (fields.has("damageType")) {
        const std::string type = fields.requiredString("damageType");
        spell.damageType = parseDamageType(type);
        if (!spell.damageType) {
            fields.fail("damageType", "unknown damage type \"" + type + "\" (expected a 5e type such as fire)");
        }
    }
    if (fields.has("addAbilityModifier")) {
        spell.addAbilityModifier = fields.requiredBool("addAbilityModifier");
    }
    if (fields.has("darts")) {
        spell.darts = fields.requiredPositiveInt("darts");
    }
    if (fields.has("cantripScaling")) {
        spell.scalesWithLevel = fields.requiredBool("cantripScaling");
        if (spell.scalesWithLevel && spell.level != 0) {
            fields.fail("cantripScaling", "only cantrips (level 0) scale with the caster's level");
        }
    }
    if (fields.has("description")) {
        spell.description = fields.requiredString("description");
    }

    // The combinations the game resolves.
    if (spell.healing && (spell.target != SpellTarget::Self || spell.resolution != SpellResolution::Automatic)) {
        fields.fail("effect", "a healing spell must target \"self\" with \"automatic\" resolution");
    }
    if (!spell.healing && spell.target == SpellTarget::Self) {
        fields.fail("target", "a damage spell must target a creature");
    }
    if (spell.areaRadius > 0 && spell.resolution != SpellResolution::SavingThrow) {
        fields.fail("area", "a 3x3 area spell must use a saving throw");
    }
    if (spell.darts > 1 && spell.resolution != SpellResolution::Automatic) {
        fields.fail("darts", "only automatic spells (Magic Missile) fire darts");
    }
    return spell;
}

} // namespace

SpellContent parseSpells(const JsonFields& fields)
{
    SpellContent content;
    if (fields.has("slotTables")) {
        const JsonFields tables = fields.requiredObject("slotTables");
        for (const std::string& name : tables.keys()) {
            content.slotTables.emplace(name, parseSlotTable(tables, name));
        }
    }
    for (const JsonFields& entry : fields.requiredObjectArray("spells")) {
        SpellDefinition spell = parseSpell(entry);
        const bool duplicate = std::any_of(content.spells.begin(), content.spells.end(),
            [&](const SpellDefinition& earlier) { return earlier.id == spell.id; });
        if (duplicate) {
            entry.fail("id", "duplicate spell id \"" + spell.id + "\"");
        }
        content.spells.push_back(std::move(spell));
    }
    return content;
}

ClassSpellcasting parseClassSpellcasting(
    const JsonFields& fields, const SpellSlotTables& tables, const std::vector<SpellDefinition>& spells)
{
    ClassSpellcasting spellcasting;
    spellcasting.ability = abilityNamed(fields, "ability");
    const std::string table = fields.requiredString("slots");
    const auto found = tables.find(table);
    if (found == tables.end()) {
        fields.fail("slots", "no slot table \"" + table + "\" in spells.json slotTables");
    }
    spellcasting.slotTable = found->second;
    if (fields.has("spellList")) {
        spellcasting.spellList =
            choiceOf(fields, "spellList", {"class", "known"}) == 0 ? SpellList::WholeClassList : SpellList::Known;
    }
    if (fields.has("startingSpells")) {
        if (spellcasting.spellList != SpellList::Known) {
            fields.fail("startingSpells", "only a \"known\" spell list (a spellbook) has starting spells");
        }
        spellcasting.startingSpells = fields.requiredStringArray("startingSpells");
        for (std::size_t i = 0; i < spellcasting.startingSpells.size(); ++i) {
            const std::string& id = spellcasting.startingSpells[i];
            const bool exists = std::any_of(
                spells.begin(), spells.end(), [&](const SpellDefinition& spell) { return spell.id == id; });
            if (!exists) {
                fields.fail("startingSpells[" + std::to_string(i) + "]", "no spell \"" + id + "\" in spells.json");
            }
        }
    }
    return spellcasting;
}

} // namespace dungeon

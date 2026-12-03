#include "Data/ItemContent.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

namespace dungeon {

namespace {

WeaponStats parseWeapon(const JsonFields& fields)
{
    WeaponStats weapon;
    weapon.damage = fields.requiredDice("damage");
    if (fields.has("damageType")) {
        const std::string type = fields.requiredString("damageType");
        const std::optional<DamageType> parsed = parseDamageType(type);
        if (!parsed) {
            fields.fail("damageType", "unknown damage type \"" + type + "\"");
        }
        weapon.damageType = *parsed;
    }
    if (fields.has("properties")) {
        const std::vector<std::string> properties = fields.requiredStringArray("properties");
        for (std::size_t i = 0; i < properties.size(); ++i) {
            const std::string& property = properties[i];
            if (property == "finesse") {
                weapon.finesse = true;
            }
            else if (property == "light") {
                weapon.light = true;
            }
            else if (property == "heavy") {
                weapon.heavy = true;
            }
            else if (property == "twoHanded") {
                weapon.twoHanded = true;
            }
            else if (property == "reach") {
                weapon.reach = true;
            }
            else {
                fields.fail("properties[" + std::to_string(i) + "]",
                    "unknown weapon property \"" + property
                        + "\" (finesse, light, heavy, twoHanded or reach; versatile and ranged are sections)");
            }
        }
    }
    if (fields.has("versatile")) {
        weapon.versatile = fields.requiredDice("versatile");
    }
    if (fields.has("ranged")) {
        const JsonFields ranged = fields.requiredObject("ranged");
        RangedStats stats;
        stats.rangeFeet = ranged.requiredPositiveInt("range");
        stats.ammo = ranged.requiredString("ammo");
        weapon.ranged = stats;
    }
    if (weapon.twoHanded && weapon.light) {
        fields.fail("properties", "a weapon can't be both light and twoHanded");
    }
    return weapon;
}

ArmourStats parseArmour(const JsonFields& fields, ItemKind kind)
{
    ArmourStats armour;
    const std::string category = fields.requiredString("category");
    if (category == "light") {
        armour.category = ArmourCategory::Light;
    }
    else if (category == "medium") {
        armour.category = ArmourCategory::Medium;
    }
    else if (category == "heavy") {
        armour.category = ArmourCategory::Heavy;
    }
    else if (category == "shield") {
        armour.category = ArmourCategory::Shield;
    }
    else {
        fields.fail("category", "unknown armour category \"" + category + "\" (light, medium, heavy or shield)");
    }
    const bool shield = armour.category == ArmourCategory::Shield;
    if (shield != (kind == ItemKind::Shield)) {
        fields.fail("category", shield ? "only a \"shield\" item can have the shield category"
                                       : "a \"shield\" item needs the shield category");
    }
    if (shield) {
        armour.armourClass = fields.has("armourClassBonus") ? fields.requiredPositiveInt("armourClassBonus") : 2;
    }
    else {
        armour.armourClass = fields.requiredPositiveInt("baseArmourClass");
    }
    return armour;
}

ItemDefinition parseItem(const JsonFields& fields, const std::vector<SpellDefinition>& spells)
{
    ItemDefinition item;
    item.id = fields.requiredString("id");
    item.name = fields.requiredString("name");
    item.glyph = fields.requiredChar("glyph");
    const std::string kind = fields.requiredString("kind");
    const std::optional<ItemKind> parsedKind = itemKindFromName(kind);
    if (!parsedKind) {
        fields.fail("kind", "unknown item kind \"" + kind + "\"");
    }
    item.kind = *parsedKind;
    item.stackable = fields.has("stackable")
        ? fields.requiredBool("stackable")
        : item.kind == ItemKind::Consumable || item.kind == ItemKind::Scroll;
    if (fields.has("value")) {
        item.value = fields.requiredInt("value");
        if (item.value < 0) {
            fields.fail("value", "must not be negative, got " + std::to_string(item.value));
        }
    }
    if (fields.has("effect")) {
        const JsonFields effect = fields.requiredObject("effect");
        ItemEffect parsed;
        if (effect.has("heal")) {
            parsed.heal = effect.requiredDice("heal");
        }
        item.effect = parsed;
    }
    if (item.kind == ItemKind::Consumable && !(item.effect && item.effect->heal)) {
        fields.fail("effect", "a consumable needs an effect (e.g. \"heal\": \"2d4+2\")");
    }
    if (fields.has("spell")) {
        if (item.kind != ItemKind::Scroll) {
            fields.fail("spell", "only a \"scroll\" item can hold a spell");
        }
        const std::string id = fields.requiredString("spell");
        const auto found = std::find_if(
            spells.begin(), spells.end(), [&](const SpellDefinition& spell) { return spell.id == id; });
        if (found == spells.end()) {
            fields.fail("spell", "no spell \"" + id + "\" in spells.json");
        }
        item.spell = static_cast<std::size_t>(found - spells.begin());
    }
    if (fields.has("weapon")) {
        if (item.kind != ItemKind::Weapon) {
            fields.fail("weapon", "only a \"weapon\" item can have weapon stats");
        }
        item.weapon = parseWeapon(fields.requiredObject("weapon"));
    }
    else if (item.kind == ItemKind::Weapon) {
        item.weapon = WeaponStats{}; // improvised: 1d4, no properties
    }
    if (fields.has("armour")) {
        if (item.kind != ItemKind::Armour && item.kind != ItemKind::Shield) {
            fields.fail("armour", "only an \"armour\" or \"shield\" item can have armour stats");
        }
        item.armour = parseArmour(fields.requiredObject("armour"), item.kind);
    }
    else if (item.kind == ItemKind::Shield) {
        item.armour = ArmourStats{ArmourCategory::Shield, 2};
    }
    else if (item.kind == ItemKind::Armour) {
        fields.fail("armour", "an \"armour\" item needs armour stats (e.g. { \"category\": \"light\", "
                              "\"baseArmourClass\": 11 })");
    }
    return item;
}

} // namespace

std::size_t itemIndex(const JsonFields& fields, std::string_view key, const std::vector<ItemDefinition>& items)
{
    const std::string id = fields.requiredString(key);
    const auto found =
        std::find_if(items.begin(), items.end(), [&](const ItemDefinition& item) { return item.id == id; });
    if (found == items.end()) {
        fields.fail(key, "no item \"" + id + "\" in items.json");
    }
    return static_cast<std::size_t>(found - items.begin());
}

namespace {

LootTable parseLootTable(const JsonFields& fields, const std::vector<ItemDefinition>& items)
{
    LootTable table;
    if (fields.has("gold")) {
        table.gold = fields.requiredDice("gold");
    }
    if (fields.has("itemChancePercent")) {
        table.itemChancePercent = fields.requiredInt("itemChancePercent");
        if (table.itemChancePercent < 0 || table.itemChancePercent > 100) {
            fields.fail("itemChancePercent", "must be between 0 and 100, got " + std::to_string(table.itemChancePercent));
        }
    }
    if (fields.has("items")) {
        for (const JsonFields& entryFields : fields.requiredObjectArray("items")) {
            LootEntry entry;
            entry.item = itemIndex(entryFields, "item", items);
            if (entryFields.has("weight")) {
                entry.weight = entryFields.requiredPositiveInt("weight");
            }
            if (entryFields.has("quantity")) {
                entry.quantity = entryFields.requiredPositiveInt("quantity");
                if (entry.quantity > 1 && !items[entry.item].stackable) {
                    entryFields.fail("quantity", "must be 1 for an item that doesn't stack");
                }
            }
            if (entryFields.has("minDepth")) {
                entry.minDepth = entryFields.requiredPositiveInt("minDepth");
            }
            table.items.push_back(entry);
        }
    }
    return table;
}

} // namespace

std::vector<ItemDefinition> parseItems(const JsonFields& fields, const std::vector<SpellDefinition>& spells)
{
    std::vector<ItemDefinition> items;
    for (const JsonFields& entry : fields.requiredObjectArray("items")) {
        ItemDefinition item = parseItem(entry, spells);
        const bool duplicate = std::any_of(
            items.begin(), items.end(), [&](const ItemDefinition& earlier) { return earlier.id == item.id; });
        if (duplicate) {
            entry.fail("id", "duplicate item id \"" + item.id + "\"");
        }
        items.push_back(std::move(item));
    }
    // Ranged weapons name their ammunition by id: resolve it now every item is known.
    const std::vector<JsonFields> entries = fields.requiredObjectArray("items");
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i].weapon && items[i].weapon->ranged) {
            RangedStats& ranged = *items[i].weapon->ranged;
            const JsonFields rangedFields = entries[i].requiredObject("weapon").requiredObject("ranged");
            ranged.ammoItem = itemIndex(rangedFields, "ammo", items);
            if (!items[ranged.ammoItem].stackable) {
                rangedFields.fail("ammo", "ammunition must be a stackable item");
            }
        }
    }
    return items;
}

namespace {

DamageType damageTypeAt(const JsonFields& fields, std::string_view key, const std::string& name)
{
    const std::optional<DamageType> type = parseDamageType(name);
    if (!type) {
        fields.fail(key, "unknown damage type \"" + name + "\" (expected a 5e type such as fire or poison)");
    }
    return *type;
}

int nonNegativeInt(const JsonFields& fields, std::string_view key)
{
    const int value = fields.requiredInt(key);
    if (value < 0) {
        fields.fail(key, "must not be negative, got " + std::to_string(value));
    }
    return value;
}

PropertyEffect parsePropertyEffect(const JsonFields& fields)
{
    PropertyEffect effect;
    if (fields.has("onHitDamage")) {
        const JsonFields damage = fields.requiredObject("onHitDamage");
        effect.onHitDamage = OnHitDamage{damage.requiredDice("dice"), damageTypeAt(damage, "type", damage.requiredString("type"))};
    }
    if (fields.has("lifeStealPercent")) {
        effect.lifeStealPercent = fields.requiredPositiveInt("lifeStealPercent");
        if (effect.lifeStealPercent > 100) {
            fields.fail("lifeStealPercent", "must be at most 100, got " + std::to_string(effect.lifeStealPercent));
        }
    }
    if (fields.has("speedBonus")) {
        effect.speedBonus = fields.requiredPositiveInt("speedBonus");
    }
    if (fields.has("armourClassBonus")) {
        effect.armourClassBonus = fields.requiredPositiveInt("armourClassBonus");
    }
    if (fields.has("resistances")) {
        const std::vector<std::string> names = fields.requiredStringArray("resistances");
        for (std::size_t i = 0; i < names.size(); ++i) {
            effect.resistances.push_back(damageTypeAt(fields, "resistances[" + std::to_string(i) + "]", names[i]));
        }
    }
    return effect;
}

PropertyDefinition parseProperty(const JsonFields& fields)
{
    PropertyDefinition property;
    property.id = fields.requiredString("id");
    property.name = fields.requiredString("name");
    const std::vector<std::string> kinds = fields.requiredStringArray("kinds");
    if (kinds.empty()) {
        fields.fail("kinds", "needs at least one item kind");
    }
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const std::optional<ItemKind> kind = itemKindFromName(kinds[i]);
        if (!kind || !canBeMagic(*kind)) {
            fields.fail("kinds[" + std::to_string(i) + "]",
                "\"" + kinds[i] + "\" can't carry magic (weapon, armour, shield, cloak, amulet or ring)");
        }
        property.kinds.push_back(*kind);
    }
    if (fields.has("minDepth")) {
        property.minDepth = fields.requiredPositiveInt("minDepth");
    }
    if (fields.has("weight")) {
        property.weight = fields.requiredPositiveInt("weight");
    }
    if (fields.has("value")) {
        property.value = nonNegativeInt(fields, "value");
    }
    property.effect = parsePropertyEffect(fields.requiredObject("effect"));
    const PropertyEffect& effect = property.effect;
    if (!effect.onHitDamage && effect.lifeStealPercent == 0 && effect.speedBonus == 0 && effect.armourClassBonus == 0
        && effect.resistances.empty()) {
        fields.fail("effect", "needs at least one of onHitDamage, lifeStealPercent, speedBonus, armourClassBonus "
                              "or resistances");
    }
    const bool weaponEffect = property.effect.onHitDamage || property.effect.lifeStealPercent > 0;
    const bool onlyWeapons = std::all_of(
        property.kinds.begin(), property.kinds.end(), [](ItemKind kind) { return kind == ItemKind::Weapon; });
    if (weaponEffect && !onlyWeapons) {
        fields.fail("kinds", "onHitDamage and lifeStealPercent only work on weapons");
    }
    return property;
}

std::vector<int> parseWeights(const JsonFields& fields, std::string_view key)
{
    const std::vector<int> weights = fields.requiredIntArray(key);
    int total = 0;
    for (std::size_t i = 0; i < weights.size(); ++i) {
        if (weights[i] < 0) {
            fields.fail(std::string{key} + "[" + std::to_string(i) + "]", "must not be negative");
        }
        total += weights[i];
    }
    if (total <= 0) {
        fields.fail(key, "needs at least one weight above 0");
    }
    return weights;
}

MagicLoot parseMagicLoot(const JsonFields& fields)
{
    MagicLoot magic;
    if (fields.has("valuePerEnhancement")) {
        magic.valuePerEnhancement = nonNegativeInt(fields, "valuePerEnhancement");
    }
    for (const JsonFields& bandFields : fields.requiredObjectArray("bands")) {
        MagicBand band;
        band.minDepth = bandFields.requiredPositiveInt("minDepth");
        band.chancePercent = bandFields.requiredInt("chancePercent");
        if (band.chancePercent < 0 || band.chancePercent > 100) {
            bandFields.fail("chancePercent", "must be between 0 and 100, got " + std::to_string(band.chancePercent));
        }
        if (bandFields.has("enhancementWeights")) {
            band.enhancementWeights = parseWeights(bandFields, "enhancementWeights");
            if (band.enhancementWeights.size() > static_cast<std::size_t>(Item::maxEnhancement) + 1) {
                bandFields.fail("enhancementWeights", "has weights past +" + std::to_string(Item::maxEnhancement)
                        + " (one weight each for +0..+" + std::to_string(Item::maxEnhancement)
                        + "; magic bonuses are capped at +" + std::to_string(Item::maxEnhancement) + ")");
            }
        }
        if (bandFields.has("propertyCountWeights")) {
            band.propertyCountWeights = parseWeights(bandFields, "propertyCountWeights");
        }
        const bool duplicate = std::any_of(magic.bands.begin(), magic.bands.end(),
            [&](const MagicBand& earlier) { return earlier.minDepth == band.minDepth; });
        if (duplicate) {
            bandFields.fail("minDepth", "another band already starts at depth " + std::to_string(band.minDepth));
        }
        magic.bands.push_back(std::move(band));
    }
    std::sort(magic.bands.begin(), magic.bands.end(),
        [](const MagicBand& a, const MagicBand& b) { return a.minDepth < b.minDepth; });
    return magic;
}

} // namespace

std::vector<PropertyDefinition> parseProperties(const JsonFields& fields)
{
    std::vector<PropertyDefinition> properties;
    for (const JsonFields& entry : fields.requiredObjectArray("properties")) {
        PropertyDefinition property = parseProperty(entry);
        const bool duplicate = std::any_of(properties.begin(), properties.end(),
            [&](const PropertyDefinition& earlier) { return earlier.id == property.id; });
        if (duplicate) {
            entry.fail("id", "duplicate property id \"" + property.id + "\"");
        }
        properties.push_back(std::move(property));
    }
    return properties;
}

LootTables parseLoot(
    const JsonFields& fields, const std::vector<ItemDefinition>& items, const std::vector<MonsterDefinition>& monsters)
{
    LootTables tables;
    if (fields.has("magic")) {
        tables.magic = parseMagicLoot(fields.requiredObject("magic"));
    }
    if (fields.has("default")) {
        tables.fallback = parseLootTable(fields.requiredObject("default"), items);
    }
    if (fields.has("monsters")) {
        const JsonFields byMonster = fields.requiredObject("monsters");
        for (const std::string& monsterId : byMonster.keys()) {
            const bool known = std::any_of(monsters.begin(), monsters.end(),
                [&](const MonsterDefinition& monster) { return monster.id == monsterId; });
            if (!known) {
                byMonster.fail(monsterId, "no monster \"" + monsterId + "\" in monsters.json");
            }
            tables.byMonster.emplace(monsterId, parseLootTable(byMonster.requiredObject(monsterId), items));
        }
    }
    return tables;
}

MerchantWares parseMerchantWares(const JsonFields& fields, const std::vector<ItemDefinition>& items)
{
    MerchantWares merchant;
    merchant.stockSize = fields.requiredInt("stockSize");
    if (merchant.stockSize < 0) {
        fields.fail("stockSize", "must not be negative, got " + std::to_string(merchant.stockSize));
    }
    for (const JsonFields& wareFields : fields.requiredObjectArray("wares")) {
        MerchantWare ware;
        ware.item = itemIndex(wareFields, "item", items);
        if (items[ware.item].value < 1) {
            wareFields.fail("item", "\"" + items[ware.item].id + "\" has no value in items.json, so it has no price");
        }
        if (wareFields.has("weight")) {
            ware.weight = wareFields.requiredPositiveInt("weight");
        }
        if (wareFields.has("quantity")) {
            ware.quantity = wareFields.requiredPositiveInt("quantity");
        }
        if (wareFields.has("minDepth")) {
            ware.minDepth = wareFields.requiredPositiveInt("minDepth");
        }
        merchant.wares.push_back(ware);
    }
    return merchant;
}

} // namespace dungeon

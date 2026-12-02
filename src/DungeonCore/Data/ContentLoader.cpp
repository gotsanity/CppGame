#include "Data/ContentLoader.h"

#include "Data/ContentError.h"
#include "Data/ItemContent.h"
#include "Data/JsonFields.h"
#include "Data/LevellingContent.h"
#include "Data/SpellContent.h"
#include "Items/Equipment.h"
#include "World/FloorGeneratorSelection.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <span>
#include <string_view>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace dungeon {

namespace {

constexpr const char* configFile = "config.json";
constexpr const char* monstersFile = "monsters.json";
constexpr const char* classesFile = "classes.json";
constexpr const char* spellsFile = "spells.json";
constexpr const char* racesFile = "races.json";
constexpr const char* itemsFile = "items.json";
constexpr const char* lootFile = "loot.json";
constexpr const char* propertiesFile = "properties.json";
constexpr const char* levellingFile = "levelling.json";
constexpr const char* merchantFile = "merchant.json";

const std::string& requiredFile(const ContentFiles& files, const std::string& name)
{
    const auto found = files.find(name);
    if (found == files.end()) {
        throw ContentError{name, "", "missing required data file"};
    }
    return found->second;
}

FloorSettings::Caves parseCaveSettings(const JsonFields& fields, const FloorSettings& floor)
{
    FloorSettings::Caves caves;
    // Past about 70% rock the smoothing turns the noise into solid rock.
    constexpr int maxFillPercent = 70;
    caves.fillPercent = fields.requiredInt("fillPercent");
    if (caves.fillPercent < 0 || caves.fillPercent > maxFillPercent) {
        fields.fail("fillPercent", "must be between 0 and " + std::to_string(maxFillPercent) + ", got " +
                                       std::to_string(caves.fillPercent));
    }
    caves.smoothingPasses = fields.requiredInt("smoothingPasses");
    if (caves.smoothingPasses < 0) {
        fields.fail("smoothingPasses", "must not be negative, got " + std::to_string(caves.smoothingPasses));
    }
    // Sectors must split the floor at least in two along its longer side, or there is one region.
    constexpr int minRegionSize = 3;
    const int maxRegionSize = std::max(floor.width, floor.height) / 2;
    caves.regionSize = fields.requiredInt("regionSize");
    if (caves.regionSize < minRegionSize || caves.regionSize > maxRegionSize) {
        fields.fail("regionSize", "must be between " + std::to_string(minRegionSize) + " and " +
                                      std::to_string(maxRegionSize) + " (half the floor's longer side), got " +
                                      std::to_string(caves.regionSize));
    }
    return caves;
}

// "generators": { "<name>": weight, ... } with names from World/FloorGeneratorSelection.cpp's
// table. A generator left out is never used.
FloorSettings::GeneratorWeights parseGeneratorWeights(const JsonFields& generators, const JsonFields& floor)
{
    const std::span<const FloorGeneratorOption> options = floorGeneratorOptions();
    for (const std::string& key : generators.keys()) {
        const bool known = std::any_of(
            options.begin(), options.end(), [&](const FloorGeneratorOption& option) { return option.name == key; });
        if (!known) {
            generators.fail(key, "is not a floor generator");
        }
    }

    FloorSettings::GeneratorWeights weights;
    int total = 0;
    for (const FloorGeneratorOption& option : options) {
        int& weight = weights.*option.weight;
        weight = 0;
        if (generators.has(option.name)) {
            weight = generators.requiredInt(option.name);
            if (weight < 0) {
                generators.fail(option.name, "must be 0 or more, got " + std::to_string(weight));
            }
            total += weight;
        }
    }
    if (total == 0) {
        floor.fail("generators", "must give at least one generator a weight above 0");
    }
    return weights;
}

FloorSettings parseFloorSettings(const JsonFields& fields)
{
    // Rooms need a wall square on every side, so the smallest workable floor is a few rooms wide.
    constexpr int minimumFloorSide = 10;

    FloorSettings floor;
    floor.width = fields.requiredPositiveInt("width");
    if (floor.width < minimumFloorSide) {
        fields.fail("width", "must be at least " + std::to_string(minimumFloorSide));
    }
    floor.height = fields.requiredPositiveInt("height");
    if (floor.height < minimumFloorSide) {
        fields.fail("height", "must be at least " + std::to_string(minimumFloorSide));
    }
    floor.loopPercent = fields.requiredInt("loopPercent");
    if (floor.loopPercent < 0 || floor.loopPercent > 100) {
        fields.fail("loopPercent", "must be between 0 and 100, got " + std::to_string(floor.loopPercent));
    }

    const JsonFields rooms = fields.requiredObject("rooms");
    floor.rooms.minSize = rooms.requiredPositiveInt("minSize");
    floor.rooms.maxSize = rooms.requiredPositiveInt("maxSize");
    if (floor.rooms.maxSize < floor.rooms.minSize) {
        rooms.fail("maxSize", "must be at least minSize (" + std::to_string(floor.rooms.minSize) + ")");
    }
    // Three rooms side by side (each with a wall between) must fit, or no looped floor is possible.
    const int widestFit = (std::min(floor.width, floor.height) - 4) / 3;
    if (floor.rooms.maxSize > widestFit) {
        rooms.fail("maxSize", "must be at most " + std::to_string(widestFit) + " to fit three rooms across a " +
                                  std::to_string(floor.width) + "x" + std::to_string(floor.height) + " floor");
    }
    floor.rooms.maxRooms = rooms.requiredPositiveInt("maxRooms");
    if (floor.rooms.maxRooms < 3) {
        rooms.fail("maxRooms", "must be at least 3 so floors can have loops");
    }
    floor.rooms.placementAttempts = rooms.requiredPositiveInt("placementAttempts");

    // Optional: without a "caves" sub-section the cave defaults apply.
    if (fields.has("caves")) {
        floor.caves = parseCaveSettings(fields.requiredObject("caves"), floor);
    }
    // Optional: without "generators" every generator keeps its default weight.
    if (fields.has("generators")) {
        floor.generatorWeights = parseGeneratorWeights(fields.requiredObject("generators"), fields);
    }
    return floor;
}

MillisecondRange parseWanderInterval(const JsonFields& wander)
{
    MillisecondRange range;
    range.min = wander.requiredPositiveInt("min");
    range.max = wander.requiredPositiveInt("max");
    if (range.max < range.min) {
        wander.fail("max", "must be at least min (" + std::to_string(range.min) + ")");
    }
    return range;
}

int requiredNonNegativeInt(const JsonFields& fields, std::string_view key)
{
    const int value = fields.requiredInt(key);
    if (value < 0) {
        fields.fail(key, "must not be negative, got " + std::to_string(value));
    }
    return value;
}

MonsterAiSettings parseMonsterAiSettings(const JsonFields& fields)
{
    MonsterAiSettings ai;
    ai.keepDistance = fields.requiredPositiveInt("keepDistance");
    ai.fleeBelowPercent = fields.requiredInt("fleeBelowPercent");
    if (ai.fleeBelowPercent < 0 || ai.fleeBelowPercent > 100) {
        fields.fail("fleeBelowPercent", "must be between 0 and 100, got " + std::to_string(ai.fleeBelowPercent));
    }
    return ai;
}

MonsterScalingSettings parseMonsterScalingSettings(const JsonFields& fields)
{
    MonsterScalingSettings scaling;
    scaling.depthsPerChallengeRating = fields.requiredPositiveInt("depthsPerChallengeRating");
    scaling.boostEveryFloors = fields.requiredPositiveInt("boostEveryFloors");
    scaling.hitPointsPerBoost = requiredNonNegativeInt(fields, "hitPointsPerBoost");
    scaling.toHitPerBoost = requiredNonNegativeInt(fields, "toHitPerBoost");
    scaling.armourClassPerBoost = requiredNonNegativeInt(fields, "armourClassPerBoost");
    return scaling;
}

Settings parseSettings(const JsonFields& fields)
{
    Settings settings;
    settings.ticksPerSecond = fields.requiredPositiveInt("ticksPerSecond");
    settings.moveIntervalMs = fields.requiredPositiveInt("moveIntervalMs");
    settings.chordWindowMs = fields.requiredPositiveInt("chordWindowMs");

    settings.monsterWanderIntervalMs = parseWanderInterval(fields.requiredObject("monsterWanderIntervalMs"));

    // Optional: without it the Settings default applies.
    if (fields.has("monstersPerFloor")) {
        settings.monstersPerFloor = fields.requiredInt("monstersPerFloor");
        if (settings.monstersPerFloor < 0) {
            fields.fail("monstersPerFloor", "must not be negative, got " + std::to_string(settings.monstersPerFloor));
        }
    }

    // Optional: without it the default radius (3) applies.
    if (fields.has("revealRadius")) {
        settings.revealRadius = fields.requiredPositiveInt("revealRadius");
    }

    // Optional: without them the MonsterAiSettings / MonsterScalingSettings defaults apply.
    if (fields.has("monsterAi")) {
        settings.monsterAi = parseMonsterAiSettings(fields.requiredObject("monsterAi"));
    }
    if (fields.has("monsterScaling")) {
        settings.monsterScaling = parseMonsterScalingSettings(fields.requiredObject("monsterScaling"));
    }
    // Optional: without it the LevellingSettings defaults apply (Data/LevellingContent.h).
    if (fields.has("levelling")) {
        settings.levelling = parseLevellingSettings(fields.requiredObject("levelling"));
    }

    // Optional: without a "floor" section the FloorSettings defaults apply.
    if (fields.has("floor")) {
        settings.floor = parseFloorSettings(fields.requiredObject("floor"));
    }

    // Optional: "merchant": { "everyFloors"?: 5, "sellRatio"?: 0.5 }.
    if (fields.has("merchant")) {
        const JsonFields merchant = fields.requiredObject("merchant");
        if (merchant.has("everyFloors")) {
            settings.merchant.everyFloors = merchant.requiredPositiveInt("everyFloors");
        }
        if (merchant.has("sellRatio")) {
            settings.merchant.sellRatio = merchant.requiredNumber("sellRatio");
            if (!(settings.merchant.sellRatio > 0.0 && settings.merchant.sellRatio < 1.0)) {
                merchant.fail("sellRatio", "must be above 0 and below 1 (selling pays less than buying), got "
                        + std::to_string(settings.merchant.sellRatio));
            }
        }
    }
    return settings;
}

AbilityScores parseAbilities(const JsonFields& fields)
{
    AbilityScores scores;
    scores.strength = fields.requiredPositiveInt("str");
    scores.dexterity = fields.requiredPositiveInt("dex");
    scores.constitution = fields.requiredPositiveInt("con");
    scores.intelligence = fields.requiredPositiveInt("int");
    scores.wisdom = fields.requiredPositiveInt("wis");
    scores.charisma = fields.requiredPositiveInt("cha");
    return scores;
}

// A 5e damage type named by `key` (e.g. "poison"); `key` may be an array element ("x[2]").
DamageType damageTypeNamed(const JsonFields& fields, std::string_view key, const std::string& name)
{
    const std::optional<DamageType> type = parseDamageType(name);
    if (!type) {
        fields.fail(key, "unknown damage type \"" + name + "\" (expected a 5e type such as poison or slashing)");
    }
    return *type;
}

MonsterAttack parseMonsterAttack(const JsonFields& fields)
{
    MonsterAttack attack;
    attack.name = fields.requiredString("name");
    attack.toHit = fields.requiredInt("toHit");
    attack.damage = fields.requiredDice("damage");
    if (fields.has("damageType")) {
        attack.damageType = damageTypeNamed(fields, "damageType", fields.requiredString("damageType"));
    }
    return attack;
}

// A ranged attack or spell: a melee attack's fields plus "range", its 5e normal range in feet.
MonsterAttack parseRangedAttack(const JsonFields& fields)
{
    MonsterAttack attack = parseMonsterAttack(fields);
    const int feet = fields.requiredInt("range");
    constexpr int feetPerSquare = 5;
    if (feet < 2 * feetPerSquare || feet % feetPerSquare != 0) {
        fields.fail("range", "must be a multiple of 5 feet, at least 10, got " + std::to_string(feet));
    }
    attack.range = feet / feetPerSquare;
    return attack;
}

// "1/8", "1/4", "1/2", or a whole number (as a string or an integer) from 0 to 30.
ChallengeRating parseChallengeRating(const JsonFields& fields, std::string_view key)
{
    const std::string text = fields.requiredStringOrInt(key);
    const std::optional<ChallengeRating> cr = challengeRatingFromText(text);
    if (!cr) {
        fields.fail(key, "expected a challenge rating (\"1/8\", \"1/4\", \"1/2\" or 0 to 30), got " + text);
    }
    return *cr;
}

MonsterDefinition parseMonster(const JsonFields& fields, const Settings& settings)
{
    MonsterDefinition monster;
    monster.id = fields.requiredString("id");
    monster.name = fields.requiredString("name");
    monster.glyph = fields.requiredChar("glyph");

    const JsonFields stats = fields.requiredObject("stats");
    monster.stats.hitPoints = stats.requiredPositiveInt("hitPoints");
    monster.stats.armourClass = stats.requiredPositiveInt("armourClass");
    monster.stats.speed = stats.requiredPositiveInt("speed");
    monster.stats.abilities = parseAbilities(stats.requiredObject("abilities"));

    monster.attack = parseMonsterAttack(fields.requiredObject("attack"));

    // Optional fields (#14): tier, AI archetype, cowardice, ranged attack and spell.
    if (fields.has("cr")) {
        monster.challengeRating = parseChallengeRating(fields, "cr");
    }
    if (fields.has("rangedAttack")) {
        monster.rangedAttack = parseRangedAttack(fields.requiredObject("rangedAttack"));
    }
    if (fields.has("spell")) {
        monster.spell = parseRangedAttack(fields.requiredObject("spell"));
    }
    if (fields.has("ai")) {
        const std::string ai = fields.requiredString("ai");
        if (ai == "brute") {
            monster.archetype = MonsterArchetype::Brute;
        }
        else if (ai == "skirmisher") {
            monster.archetype = MonsterArchetype::Skirmisher;
            if (!monster.rangedAttack) {
                fields.fail("rangedAttack", "missing: a skirmisher needs a ranged attack");
            }
        }
        else if (ai == "caster") {
            monster.archetype = MonsterArchetype::Caster;
            if (!monster.spell) {
                fields.fail("spell", "missing: a caster needs a spell");
            }
        }
        else {
            fields.fail("ai", "expected \"brute\", \"skirmisher\" or \"caster\", got \"" + ai + "\"");
        }
    }
    if (fields.has("cowardly")) {
        monster.cowardly = fields.requiredBool("cowardly");
    }
    // Optional: the 5e creature type ("undead" is what Turn Undead affects).
    if (fields.has("type")) {
        monster.creatureType = fields.requiredString("type");
    }

    monster.detectionRadius = fields.requiredInt("detectionRadius");
    if (monster.detectionRadius < 0) {
        fields.fail("detectionRadius", "must not be negative, got " + std::to_string(monster.detectionRadius));
    }
    // Optional: without its own interval a monster wanders on the config's timing.
    monster.wanderIntervalMs = fields.has("wanderIntervalMs")
        ? parseWanderInterval(fields.requiredObject("wanderIntervalMs"))
        : settings.monsterWanderIntervalMs;
    return monster;
}

std::vector<MonsterDefinition> parseMonsters(const JsonFields& fields, const Settings& settings)
{
    std::vector<MonsterDefinition> monsters;
    for (const JsonFields& entry : fields.requiredObjectArray("monsters")) {
        MonsterDefinition monster = parseMonster(entry, settings);
        const bool duplicate = std::any_of(monsters.begin(), monsters.end(),
            [&](const MonsterDefinition& earlier) { return earlier.id == monster.id; });
        if (duplicate) {
            entry.fail("id", "duplicate monster id \"" + monster.id + "\"");
        }
        monsters.push_back(std::move(monster));
    }
    return monsters;
}

// "str", "dex", "con", "int", "wis" or "cha" (the keys used in "abilities" objects).
Ability parseAbilityName(const JsonFields& fields, std::string_view key, const std::string& name)
{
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

// An optional array of skill ids ("stealth", "sleight_of_hand"); empty when absent.
std::vector<Skill> parseSkillNames(const JsonFields& fields, std::string_view key)
{
    std::vector<Skill> skills;
    if (!fields.has(key)) {
        return skills;
    }
    const std::vector<std::string> ids = fields.requiredStringArray(key);
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const std::optional<Skill> skill = skillFromId(ids[i]);
        if (!skill) {
            fields.fail(std::string{key} + "[" + std::to_string(i) + "]",
                "expected a 5e skill id (e.g. \"stealth\", \"sleight_of_hand\"), got \"" + ids[i] + "\"");
        }
        skills.push_back(*skill);
    }
    return skills;
}

// Ability bonuses: any of "str" ... "cha", each defaulting to 0.
AbilityScores parseAbilityBonuses(const JsonFields& fields)
{
    for (const std::string& key : fields.keys()) {
        parseAbilityName(fields, key, key); // rejects unknown keys
    }
    const auto bonus = [&](const char* key) { return fields.has(key) ? fields.requiredInt(key) : 0; };
    return AbilityScores{bonus("str"), bonus("dex"), bonus("con"), bonus("int"), bonus("wis"), bonus("cha")};
}

// Every item id names an item in `items`; equipped items must each fit their default slot
// beside the ones before them (Items/Equipment.h).
StartingGear parseStartingGear(const JsonFields& fields, const std::vector<ItemDefinition>& items)
{
    StartingGear gear;
    if (fields.has("equip")) {
        const std::vector<std::string> ids = fields.requiredStringArray("equip");
        Equipment worn;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            const std::string key = "equip[" + std::to_string(i) + "]";
            const auto found = std::find_if(
                items.begin(), items.end(), [&](const ItemDefinition& item) { return item.id == ids[i]; });
            if (found == items.end()) {
                fields.fail(key, "no item \"" + ids[i] + "\" in items.json");
            }
            const std::optional<EquipmentSlot> slot = defaultSlotFor(*found, worn);
            if (!slot) {
                fields.fail(key, "the " + found->name + " can't be equipped");
            }
            if (worn.in(*slot)) {
                fields.fail(key, "the " + std::string{nameOf(*slot)} + " slot is already taken");
            }
            if (const std::string problem = equipProblem(*found, *slot, worn, items); !problem.empty()) {
                fields.fail(key, problem);
            }
            const auto index = static_cast<std::size_t>(found - items.begin());
            worn.in(*slot) = Item{index, 1};
            gear.equipped.push_back(index);
        }
    }
    if (fields.has("items")) {
        for (const JsonFields& entry : fields.requiredObjectArray("items")) {
            StartingItem carried;
            carried.item = itemIndex(entry, "item", items);
            if (entry.has("quantity")) {
                carried.quantity = entry.requiredPositiveInt("quantity");
                if (carried.quantity > 1 && !items[carried.item].stackable) {
                    entry.fail("quantity", "must be 1 for an item that doesn't stack");
                }
            }
            gear.items.push_back(carried);
        }
    }
    return gear;
}

ClassDefinition parseClass(
    const JsonFields& fields, const std::vector<ItemDefinition>& items, const SpellSlotTables& slotTables,
    const std::vector<SpellDefinition>& spells)
{
    ClassDefinition definition;
    definition.id = fields.requiredString("id");
    definition.name = fields.requiredString("name");
    definition.hitDie = fields.requiredInt("hitDie");
    constexpr int hitDice[]{6, 8, 10, 12};
    if (std::find(std::begin(hitDice), std::end(hitDice), definition.hitDie) == std::end(hitDice)) {
        fields.fail("hitDie", "must be 6, 8, 10 or 12, got " + std::to_string(definition.hitDie));
    }
    const std::vector<std::string> saves = fields.requiredStringArray("savingThrows");
    for (std::size_t i = 0; i < saves.size(); ++i) {
        definition.savingThrows.push_back(
            parseAbilityName(fields, "savingThrows[" + std::to_string(i) + "]", saves[i]));
    }
    definition.startingGear = parseStartingGear(fields.requiredObject("startingGear"), items);
    // Optional: skill proficiencies and Expertise (Core/Skills.h); expertise needs proficiency.
    definition.skillProficiencies = parseSkillNames(fields, "skills");
    definition.expertise = parseSkillNames(fields, "expertise");
    for (std::size_t i = 0; i < definition.expertise.size(); ++i) {
        const Skill skill = definition.expertise[i];
        if (std::find(definition.skillProficiencies.begin(), definition.skillProficiencies.end(), skill)
            == definition.skillProficiencies.end()) {
            fields.fail("expertise[" + std::to_string(i) + "]",
                "Expertise needs proficiency: \"" + std::string{skillInfo(skill).id} + "\" is not in \"skills\"");
        }
    }
    // Optional: class features by level (Entities/ClassFeature.h).
    if (fields.has("features")) {
        for (const JsonFields& entry : fields.requiredObjectArray("features")) {
            ClassFeature feature;
            feature.level = entry.requiredPositiveInt("level");
            feature.id = entry.requiredString("id");
            feature.name = entry.requiredString("name");
            definition.features.push_back(std::move(feature));
        }
    }
    // Optional: casters only (Data/SpellContent.h); the slot table comes from spells.json.
    if (fields.has("spellcasting")) {
        definition.spellcasting = parseClassSpellcasting(fields.requiredObject("spellcasting"), slotTables, spells);
    }
    return definition;
}

RacialTrait parseTrait(const JsonFields& fields)
{
    RacialTrait trait;
    trait.id = fields.requiredString("id");
    trait.name = fields.requiredString("name");
    trait.description = fields.requiredString("description");
    // Optional effects (see Entities/RacialTrait.h).
    if (fields.has("revealRadius")) {
        trait.revealRadius = fields.requiredPositiveInt("revealRadius");
    }
    if (fields.has("detectionRangeBonus")) {
        trait.detectionRangeBonus = fields.requiredInt("detectionRangeBonus");
        if (trait.detectionRangeBonus < 0) {
            fields.fail("detectionRangeBonus", "must not be negative, got " + std::to_string(trait.detectionRangeBonus));
        }
    }
    if (fields.has("surprisesUnreadyFoes")) {
        trait.surprisesUnreadyFoes = fields.requiredBool("surprisesUnreadyFoes");
    }
    if (fields.has("rerollNaturalOnes")) {
        trait.rerollNaturalOnes = fields.requiredBool("rerollNaturalOnes");
    }
    if (fields.has("resistances")) {
        const std::vector<std::string> names = fields.requiredStringArray("resistances");
        for (std::size_t i = 0; i < names.size(); ++i) {
            trait.resistances.push_back(damageTypeNamed(fields, "resistances[" + std::to_string(i) + "]", names[i]));
        }
    }
    return trait;
}

RaceDefinition parseRace(const JsonFields& fields)
{
    RaceDefinition definition;
    definition.id = fields.requiredString("id");
    definition.name = fields.requiredString("name");
    definition.speed = fields.requiredPositiveInt("speed");
    definition.abilityBonuses = parseAbilityBonuses(fields.requiredObject("abilityBonuses"));
    definition.trait = parseTrait(fields.requiredObject("trait"));
    // Optional: "small" or "medium" (the default).
    if (fields.has("size")) {
        const std::string size = fields.requiredString("size");
        if (size != "small" && size != "medium") {
            fields.fail("size", "expected \"small\" or \"medium\", got \"" + size + "\"");
        }
        definition.small = size == "small";
    }
    return definition;
}

// Every element of the array `key`, parsed by `parse`; ids must be unique.
template <typename Definition, typename Parse>
std::vector<Definition> parseDefinitions(const JsonFields& fields, std::string_view key, Parse parse)
{
    std::vector<Definition> definitions;
    for (const JsonFields& entry : fields.requiredObjectArray(key)) {
        Definition definition = parse(entry);
        const bool duplicate = std::any_of(definitions.begin(), definitions.end(),
            [&](const Definition& earlier) { return earlier.id == definition.id; });
        if (duplicate) {
            entry.fail("id", "duplicate id \"" + definition.id + "\"");
        }
        definitions.push_back(std::move(definition));
    }
    return definitions;
}

// Reads every *.json file directly inside `directory`, keyed by file name.
ContentFiles readJsonFiles(const std::filesystem::path& directory)
{
    ContentFiles files;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator{directory, error}) {
        const std::filesystem::path& path = entry.path();
        if (!entry.is_regular_file() || path.extension() != ".json") {
            continue;
        }
        std::ifstream stream{path, std::ios::binary};
        if (!stream) {
            throw ContentError{path.string(), "", "file cannot be read"};
        }
        files.emplace(path.filename().string(),
            std::string{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}});
    }
    return files; // a missing directory reads as no files; loadContent names what is missing
}

} // namespace

ContentSet loadContent(const ContentFiles& files)
{
    const nlohmann::json configJson = parseDataFile(configFile, requiredFile(files, configFile));

    ContentSet content;
    content.settings = parseSettings(JsonFields{configJson, configFile});

    // Optional: without monsters.json the floors have no monsters.
    if (const auto monsters = files.find(monstersFile); monsters != files.end()) {
        const nlohmann::json monstersJson = parseDataFile(monstersFile, monsters->second);
        content.monsters = parseMonsters(JsonFields{monstersJson, monstersFile}, content.settings);
    }
    // Optional: without spells.json nobody can cast. (Spells come before items and classes:
    // a scroll names a spell, and a class's "spellcasting" names a slot table and starting spells.)
    SpellSlotTables slotTables;
    if (const auto spells = files.find(spellsFile); spells != files.end()) {
        const nlohmann::json spellsJson = parseDataFile(spellsFile, spells->second);
        SpellContent spellContent = parseSpells(JsonFields{spellsJson, spellsFile});
        content.spells = std::move(spellContent.spells);
        slotTables = std::move(spellContent.slotTables);
    }
    // Optional: without items.json there are no items; without loot.json monsters drop nothing.
    // (Items come before classes: class starting gear names them.)
    if (const auto items = files.find(itemsFile); items != files.end()) {
        const nlohmann::json itemsJson = parseDataFile(itemsFile, items->second);
        content.items = parseItems(JsonFields{itemsJson, itemsFile}, content.spells);
    }
    // Optional: without classes.json / races.json a game can't run character creation.
    if (const auto classes = files.find(classesFile); classes != files.end()) {
        const nlohmann::json classesJson = parseDataFile(classesFile, classes->second);
        content.classes = parseDefinitions<ClassDefinition>(JsonFields{classesJson, classesFile}, "classes",
            [&](const JsonFields& fields) { return parseClass(fields, content.items, slotTables, content.spells); });
    }
    if (const auto races = files.find(racesFile); races != files.end()) {
        const nlohmann::json racesJson = parseDataFile(racesFile, races->second);
        content.races = parseDefinitions<RaceDefinition>(JsonFields{racesJson, racesFile}, "races", parseRace);
    }

    // Optional: without properties.json no item rolls magic properties (a +N still can).
    if (const auto properties = files.find(propertiesFile); properties != files.end()) {
        const nlohmann::json propertiesJson = parseDataFile(propertiesFile, properties->second);
        content.properties = parseProperties(JsonFields{propertiesJson, propertiesFile});
    }
    if (const auto loot = files.find(lootFile); loot != files.end()) {
        const nlohmann::json lootJson = parseDataFile(lootFile, loot->second);
        content.loot = parseLoot(JsonFields{lootJson, lootFile}, content.items, content.monsters);
    }
    // Optional: without levelling.json kills give no XP and the player stays at level 1.
    if (const auto levelling = files.find(levellingFile); levelling != files.end()) {
        const nlohmann::json levellingJson = parseDataFile(levellingFile, levelling->second);
        content.levelling = parseLevellingTable(JsonFields{levellingJson, levellingFile}, content.monsters);
    }
    // Optional: without merchant.json the merchant has nothing to sell.
    if (const auto merchant = files.find(merchantFile); merchant != files.end()) {
        const nlohmann::json merchantJson = parseDataFile(merchantFile, merchant->second);
        content.merchant = parseMerchantWares(JsonFields{merchantJson, merchantFile}, content.items);
    }
    return content;
}

ContentSet loadContentDirectory(const std::filesystem::path& directory)
{
    const ContentFiles files = readJsonFiles(directory);
    try {
        return loadContent(files);
    }
    catch (const ContentError& error) {
        // Name the file by its full path so the player knows exactly which file to fix.
        throw ContentError{(directory / error.file()).string(), error.field(), error.problem()};
    }
}

} // namespace dungeon

#include "Data/ContentLoader.h"

#include "Data/ContentError.h"
#include "Data/JsonFields.h"
#include "World/FloorGeneratorSelection.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace dungeon {

namespace {

constexpr const char* configFile = "config.json";
constexpr const char* monstersFile = "monsters.json";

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

    // Optional: without a "floor" section the FloorSettings defaults apply.
    if (fields.has("floor")) {
        settings.floor = parseFloorSettings(fields.requiredObject("floor"));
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

MonsterAttack parseMonsterAttack(const JsonFields& fields)
{
    MonsterAttack attack;
    attack.name = fields.requiredString("name");
    attack.toHit = fields.requiredInt("toHit");
    attack.damage = fields.requiredDice("damage");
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
    if (text == "1/8") {
        return ChallengeRating{1};
    }
    if (text == "1/4") {
        return ChallengeRating{2};
    }
    if (text == "1/2") {
        return ChallengeRating{4};
    }
    constexpr int maxChallengeRating = 30;
    const bool digits = !text.empty() && text.size() <= 2
        && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (!digits || std::stoi(text) > maxChallengeRating) {
        fields.fail(key, "expected a challenge rating (\"1/8\", \"1/4\", \"1/2\" or 0 to 30), got " + text);
    }
    return ChallengeRating{std::stoi(text) * 8};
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

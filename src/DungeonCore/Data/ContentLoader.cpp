#include "Data/ContentLoader.h"

#include "Data/ContentError.h"
#include "Data/JsonFields.h"
#include "World/FloorGeneratorSelection.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <system_error>

namespace dungeon {

namespace {

constexpr const char* configFile = "config.json";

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

Settings parseSettings(const JsonFields& fields)
{
    Settings settings;
    settings.ticksPerSecond = fields.requiredPositiveInt("ticksPerSecond");
    settings.moveIntervalMs = fields.requiredPositiveInt("moveIntervalMs");
    settings.chordWindowMs = fields.requiredPositiveInt("chordWindowMs");

    const JsonFields wander = fields.requiredObject("monsterWanderIntervalMs");
    settings.monsterWanderIntervalMs.min = wander.requiredPositiveInt("min");
    settings.monsterWanderIntervalMs.max = wander.requiredPositiveInt("max");
    if (settings.monsterWanderIntervalMs.max < settings.monsterWanderIntervalMs.min) {
        wander.fail("max", "must be at least min (" + std::to_string(settings.monsterWanderIntervalMs.min) + ")");
    }

    // Optional: without it the default radius (3) applies.
    if (fields.has("revealRadius")) {
        settings.revealRadius = fields.requiredPositiveInt("revealRadius");
    }

    // Optional: without a "floor" section the FloorSettings defaults apply.
    if (fields.has("floor")) {
        settings.floor = parseFloorSettings(fields.requiredObject("floor"));
    }
    return settings;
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

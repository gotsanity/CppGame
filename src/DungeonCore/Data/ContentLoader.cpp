#include "Data/ContentLoader.h"

#include "Data/JsonFields.h"

#include <string>

namespace dungeon {

namespace {

constexpr const char* configFile = "config.json";

Config parseConfig(const JsonFields& fields)
{
    Config config;
    config.tickRate = fields.requiredPositiveInt("tickRate");
    config.movementIntervalMs = fields.requiredPositiveInt("movementIntervalMs");
    config.chordWindowMs = fields.requiredPositiveInt("chordWindowMs");

    const JsonFields wander = fields.requiredObject("monsterWanderIntervalMs");
    config.monsterWanderIntervalMs.min = wander.requiredPositiveInt("min");
    config.monsterWanderIntervalMs.max = wander.requiredPositiveInt("max");
    if (config.monsterWanderIntervalMs.max < config.monsterWanderIntervalMs.min) {
        wander.fail("max", "must be at least min (" + std::to_string(config.monsterWanderIntervalMs.min) + ")");
    }
    return config;
}

} // namespace

ContentSet loadContent(const ContentFiles& files)
{
    const nlohmann::json configJson = parseDataFile(configFile, files.find(configFile)->second);

    ContentSet content;
    content.config = parseConfig(JsonFields{configJson, configFile});
    return content;
}

ContentSet loadContentDirectory(const std::filesystem::path&)
{
    return {};
}

} // namespace dungeon

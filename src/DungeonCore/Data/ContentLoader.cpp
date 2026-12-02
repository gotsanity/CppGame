#include "Data/ContentLoader.h"

#include "Data/ContentError.h"
#include "Data/JsonFields.h"

#include <fstream>
#include <iterator>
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

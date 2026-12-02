#include "Graveyard/Graveyard.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <tuple>
#include <stdexcept>
#include <string>

namespace dungeon {

namespace {

using nlohmann::json;

json toJson(const RunRecord& record)
{
    json line{
        {"deepestFloor", record.deepestFloor},
        {"level", record.level},
        {"class", record.className},
        {"race", record.raceName},
        {"killer", record.killer},
        {"gold", record.gold},
    };
    line["seed"] = record.seed ? json(*record.seed) : json(nullptr);
    return line;
}

RunRecord fromJson(const json& line)
{
    RunRecord record;
    record.deepestFloor = line.at("deepestFloor").get<int>();
    record.level = line.at("level").get<int>();
    record.className = line.at("class").get<std::string>();
    record.raceName = line.at("race").get<std::string>();
    record.killer = line.at("killer").get<std::string>();
    record.gold = line.at("gold").get<int>();
    const json& seed = line.at("seed");
    if (!seed.is_null()) {
        record.seed = seed.get<std::uint64_t>();
    }
    return record;
}

} // namespace

void appendRecord(const std::filesystem::path& path, const RunRecord& record)
{
    std::ofstream out{path, std::ios::binary | std::ios::app};
    if (!out) {
        throw std::runtime_error{"cannot open the graveyard file for writing: " + path.string()};
    }
    out << toJson(record).dump() << '\n';
    if (!out) {
        throw std::runtime_error{"cannot write to the graveyard file: " + path.string()};
    }
}

GraveyardContents readGraveyard(const std::filesystem::path& path)
{
    GraveyardContents contents;
    std::ifstream in{path, std::ios::binary};
    if (!in) {
        return contents; // no graveyard yet
    }
    std::string text;
    for (int lineNumber = 1; std::getline(in, text); ++lineNumber) {
        if (text.find_first_not_of(" \t\r") == std::string::npos) {
            continue; // blank
        }
        const auto skip = [&](const std::string& why) {
            contents.notes.push_back("line " + std::to_string(lineNumber) + " skipped: " + why);
        };
        const json line = json::parse(text, nullptr, false); // no exceptions: a bad line is discarded
        if (line.is_discarded()) {
            skip("not valid JSON");
            continue;
        }
        if (!line.is_object()) {
            skip("not a run record");
            continue;
        }
        try {
            contents.records.push_back(fromJson(line));
        }
        catch (const json::exception&) {
            skip("a field is missing or has the wrong type");
        }
    }
    return contents;
}

std::vector<RunRecord> rankHighScores(std::vector<RunRecord> records)
{
    std::stable_sort(records.begin(), records.end(), [](const RunRecord& a, const RunRecord& b) {
        return std::tie(a.deepestFloor, a.level, a.gold) > std::tie(b.deepestFloor, b.level, b.gold);
    });
    return records;
}

} // namespace dungeon

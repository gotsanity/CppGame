#pragma once

#include "Core/Dice.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace dungeon {

// Parses one data file's text. The top level must be a JSON object.
// Throws ContentError naming the file if the text is malformed.
nlohmann::json parseDataFile(const std::string& file, const std::string& text);

// Reads typed fields out of one JSON object in a data file. Every accessor throws
// ContentError naming the file and the dotted field path ("monsterWanderIntervalMs.min")
// when a field is missing, has the wrong type or holds an invalid value.
// Data parsers (Data/ContentLoader.cpp) use this so errors are uniform across files.
class JsonFields {
public:
    JsonFields(const nlohmann::json& object, std::string file, std::string path = {});

    // True if the object has `key` (for optional sections that fall back to defaults).
    bool has(std::string_view key) const;
    // Every key in the object (for sections keyed by name, e.g. to reject unknown names).
    std::vector<std::string> keys() const;

    int requiredInt(std::string_view key) const;
    // As requiredInt, but the value must also be >= 1.
    int requiredPositiveInt(std::string_view key) const;
    bool requiredBool(std::string_view key) const;
    // Any JSON number (integer or not).
    double requiredNumber(std::string_view key) const;
    JsonFields requiredObject(std::string_view key) const;
    // A non-empty string.
    std::string requiredString(std::string_view key) const;
    // A non-empty string, or an integer returned as its decimal text (a CR: "1/2" or 3).
    std::string requiredStringOrInt(std::string_view key) const;
    // A string of exactly one printable ASCII character (map glyphs).
    char requiredChar(std::string_view key) const;
    // A dice notation string such as "2d6+3" (Core/Dice.h).
    DiceExpression requiredDice(std::string_view key) const;
    // An array whose every element is an object; element i is named "key[i]" in errors.
    std::vector<JsonFields> requiredObjectArray(std::string_view key) const;
    // An array of non-empty strings (it may be empty); element i is named "key[i]" in errors.
    std::vector<std::string> requiredStringArray(std::string_view key) const;
    // An array of integers (it may be empty); element i is named "key[i]" in errors.
    std::vector<int> requiredIntArray(std::string_view key) const;

    // Reports an invalid value for `key` (e.g. a cross-field check like min <= max).
    [[noreturn]] void fail(std::string_view key, const std::string& problem) const;

private:
    const nlohmann::json& required(std::string_view key) const;
    std::string pathOf(std::string_view key) const;

    const nlohmann::json& object_;
    std::string file_;
    std::string path_;
};

} // namespace dungeon

#include "Data/JsonFields.h"

#include "Data/ContentError.h"

#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

namespace dungeon {

namespace {

// "a string", "an array", ... for error messages.
std::string describeType(const nlohmann::json& value)
{
    if (value.is_number_float()) {
        return "a fractional number";
    }
    const std::string name = value.type_name();
    const bool vowel = name.find_first_of("aeiou") == 0;
    return (vowel ? "an " : "a ") + name;
}

} // namespace

nlohmann::json parseDataFile(const std::string& file, const std::string& text)
{
    try {
        nlohmann::json json = nlohmann::json::parse(text);
        if (!json.is_object()) {
            throw ContentError{file, "", "expected an object at the top level, got " + describeType(json)};
        }
        return json;
    }
    catch (const nlohmann::json::parse_error& error) {
        throw ContentError{file, "", std::string{"not valid JSON ("} + error.what() + ")"};
    }
}

JsonFields::JsonFields(const nlohmann::json& object, std::string file, std::string path)
    : object_{object}
    , file_{std::move(file)}
    , path_{std::move(path)}
{
}

bool JsonFields::has(std::string_view key) const
{
    return object_.contains(key);
}

std::vector<std::string> JsonFields::keys() const
{
    std::vector<std::string> result;
    for (const auto& item : object_.items()) {
        result.push_back(item.key());
    }
    return result;
}

int JsonFields::requiredInt(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_number_integer()) {
        fail(key, "expected an integer, got " + describeType(value));
    }
    const bool fits = value.is_number_unsigned()
        ? value.get<unsigned long long>() <= static_cast<unsigned long long>(std::numeric_limits<int>::max())
        : value.get<long long>() >= std::numeric_limits<int>::min()
            && value.get<long long>() <= std::numeric_limits<int>::max();
    if (!fits) {
        fail(key, "integer " + value.dump() + " is out of range");
    }
    return value.get<int>();
}

int JsonFields::requiredPositiveInt(std::string_view key) const
{
    const int value = requiredInt(key);
    if (value < 1) {
        fail(key, "must be at least 1, got " + std::to_string(value));
    }
    return value;
}

double JsonFields::requiredNumber(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_number()) {
        fail(key, "expected a number, got " + describeType(value));
    }
    return value.get<double>();
}

bool JsonFields::requiredBool(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_boolean()) {
        fail(key, "expected true or false, got " + describeType(value));
    }
    return value.get<bool>();
}

JsonFields JsonFields::requiredObject(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_object()) {
        fail(key, "expected an object, got " + describeType(value));
    }
    return JsonFields{value, file_, pathOf(key)};
}

std::string JsonFields::requiredString(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_string()) {
        fail(key, "expected a string, got " + describeType(value));
    }
    std::string text = value.get<std::string>();
    if (text.empty()) {
        fail(key, "must not be empty");
    }
    return text;
}

std::string JsonFields::requiredStringOrInt(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (value.is_number_integer()) {
        return value.dump();
    }
    if (!value.is_string()) {
        fail(key, "expected a string or an integer, got " + describeType(value));
    }
    return requiredString(key);
}

char JsonFields::requiredChar(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_string()) {
        fail(key, "expected a string, got " + describeType(value));
    }
    const std::string text = value.get<std::string>();
    const bool printableAscii = text.size() == 1 && text[0] >= ' ' && text[0] <= '~';
    if (!printableAscii) {
        fail(key, "expected one character (printable ASCII), got \"" + text + "\"");
    }
    return text[0];
}

DiceExpression JsonFields::requiredDice(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_string()) {
        fail(key, "expected dice notation (a string such as \"1d6+2\"), got " + describeType(value));
    }
    try {
        return parseDice(value.get<std::string>());
    }
    catch (const std::invalid_argument& error) {
        fail(key, error.what());
    }
}

std::vector<JsonFields> JsonFields::requiredObjectArray(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_array()) {
        fail(key, "expected an array, got " + describeType(value));
    }
    std::vector<JsonFields> elements;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const std::string element = std::string{key} + "[" + std::to_string(i) + "]";
        if (!value[i].is_object()) {
            fail(element, "expected an object, got " + describeType(value[i]));
        }
        elements.emplace_back(value[i], file_, pathOf(element));
    }
    return elements;
}

std::vector<std::string> JsonFields::requiredStringArray(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_array()) {
        fail(key, "expected an array, got " + describeType(value));
    }
    std::vector<std::string> elements;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const std::string element = std::string{key} + "[" + std::to_string(i) + "]";
        if (!value[i].is_string()) {
            fail(element, "expected a string, got " + describeType(value[i]));
        }
        std::string text = value[i].get<std::string>();
        if (text.empty()) {
            fail(element, "must not be empty");
        }
        elements.push_back(std::move(text));
    }
    return elements;
}

std::vector<int> JsonFields::requiredIntArray(std::string_view key) const
{
    const nlohmann::json& value = required(key);
    if (!value.is_array()) {
        fail(key, "expected an array, got " + describeType(value));
    }
    std::vector<int> elements;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const std::string element = std::string{key} + "[" + std::to_string(i) + "]";
        // Each element is read as a one-field object so requiredInt's checks apply.
        const nlohmann::json wrapper{{element, value[i]}};
        elements.push_back(JsonFields{wrapper, file_, path_}.requiredInt(element));
    }
    return elements;
}

void JsonFields::fail(std::string_view key, const std::string& problem) const
{
    throw ContentError{file_, pathOf(key), problem};
}

const nlohmann::json& JsonFields::required(std::string_view key) const
{
    const auto found = object_.find(key);
    if (found == object_.end()) {
        fail(key, "missing required field");
    }
    return *found;
}

std::string JsonFields::pathOf(std::string_view key) const
{
    return path_.empty() ? std::string{key} : path_ + "." + std::string{key};
}

} // namespace dungeon

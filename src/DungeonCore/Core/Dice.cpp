#include "Core/Dice.h"

#include <charconv>
#include <cstddef>
#include <stdexcept>
#include <system_error>

namespace dungeon {

namespace {

// Reads an unsigned decimal number at the front of `text`, advancing past it.
bool readNumber(std::string_view& text, int& number)
{
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || end == text.data()) {
        return false;
    }
    text.remove_prefix(static_cast<std::size_t>(end - text.data()));
    return true;
}

[[noreturn]] void invalid(std::string_view notation, const std::string& problem)
{
    throw std::invalid_argument{"\"" + std::string{notation} + "\" is not dice notation: " + problem};
}

} // namespace

DiceExpression parseDice(std::string_view notation)
{
    std::string_view rest = notation;
    DiceExpression dice;
    if (!rest.empty() && rest.front() != 'd' && !readNumber(rest, dice.count)) {
        invalid(notation, "expected NdS+M, e.g. 2d6+3");
    }
    if (rest.empty() || rest.front() != 'd') {
        invalid(notation, "expected 'd' after the number of dice");
    }
    rest.remove_prefix(1);
    if (!readNumber(rest, dice.sides)) {
        invalid(notation, "expected the number of sides after 'd'");
    }
    if (!rest.empty()) {
        const char sign = rest.front();
        if (sign != '+' && sign != '-') {
            invalid(notation, "expected +M or -M after the dice");
        }
        rest.remove_prefix(1);
        if (!readNumber(rest, dice.modifier)) {
            invalid(notation, "expected a number after the sign");
        }
        if (sign == '-') {
            dice.modifier = -dice.modifier;
        }
    }
    if (!rest.empty()) {
        invalid(notation, "unexpected characters at the end");
    }
    if (dice.count < 1) {
        invalid(notation, "needs at least one die");
    }
    if (dice.sides < 2) {
        invalid(notation, "a die needs at least two sides");
    }
    return dice;
}

std::string toString(const DiceExpression& dice)
{
    std::string text = std::to_string(dice.count) + "d" + std::to_string(dice.sides);
    if (dice.modifier > 0) {
        text += "+" + std::to_string(dice.modifier);
    }
    else if (dice.modifier < 0) {
        text += "-" + std::to_string(-dice.modifier);
    }
    return text;
}

DiceRoll roll(const DiceExpression& dice, RandomSource& random, bool critical)
{
    DiceRoll result;
    result.modifier = dice.modifier;
    result.total = dice.modifier;
    const int count = critical ? dice.count * 2 : dice.count;
    for (int i = 0; i < count; ++i) {
        const int die = random.uniformInt(1, dice.sides);
        result.dice.push_back(die);
        result.total += die;
    }
    return result;
}

int rollD20(RandomSource& random)
{
    return random.uniformInt(1, 20);
}

std::string describe(const DiceRoll& roll)
{
    std::string text;
    for (const int die : roll.dice) {
        text += (text.empty() ? "" : " + ") + std::to_string(die);
    }
    if (roll.modifier > 0) {
        text += " + " + std::to_string(roll.modifier);
    }
    else if (roll.modifier < 0) {
        text += " - " + std::to_string(-roll.modifier);
    }
    return text;
}

} // namespace dungeon

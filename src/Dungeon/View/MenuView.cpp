#include "View/MenuView.h"

#include "Core/Dice.h"
#include "Display/ScreenLayout.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace dungeon::view {

namespace {

using console::colour::darkGrey;
using console::colour::grey;
using console::colour::white;
using console::colour::yellow;

void centred(console::ScreenBuffer& frame, int row, std::string_view line, WORD attributes)
{
    frame.text((layout::screen.width - static_cast<int>(line.size())) / 2, row, line, attributes);
}

std::string signedNumber(int value)
{
    return (value < 0 ? "" : "+") + std::to_string(value);
}

// Pads (or cuts) `text` to `width` characters.
std::string column(std::string text, std::size_t width)
{
    text.resize(width, ' ');
    return text;
}

constexpr std::array<const char*, 6> abilityNames{"STR", "DEX", "CON", "INT", "WIS", "CHA"};

constexpr std::array<Ability, 6> abilities{
    Ability::Strength, Ability::Dexterity, Ability::Constitution,
    Ability::Intelligence, Ability::Wisdom, Ability::Charisma,
};

void drawOptions(console::ScreenBuffer& frame, int top, std::string_view heading, const std::vector<CreationOption>& options,
    const std::optional<std::string>& chosen, char firstKey)
{
    frame.text(4, top, heading, darkGrey);
    for (std::size_t i = 0; i < options.size(); ++i) {
        const CreationOption& option = options[i];
        const bool picked = chosen && *chosen == option.id;
        const std::string key{static_cast<char>(firstKey + static_cast<int>(i))};
        const int row = top + 1 + static_cast<int>(i);
        frame.text(4, row, (picked ? "> " : "  ") + key + "  " + column(option.name, 10), picked ? yellow : white);
        frame.text(22, row, option.summary.substr(0, 96), grey);
    }
}

} // namespace

void drawTitle(console::ScreenBuffer& frame, const std::optional<std::string>& seedEntry)
{
    frame.clear();
    const int middle = layout::screen.height / 2;
    centred(frame, middle - 8, "D U N G E O N", yellow);
    centred(frame, middle - 6, "An endless D&D 5e-lite dungeon", grey);
    if (seedEntry) {
        centred(frame, middle - 2, "Seed: " + *seedEntry + "_", white);
        centred(frame, middle + 1, "0-9: type the seed   Backspace: delete   Enter: start   Esc: back", darkGrey);
        return;
    }
    centred(frame, middle - 2, "N   New run (random seed)", white);
    centred(frame, middle - 1, "S   New run with a seed  ", white);
    centred(frame, middle, "G   Graveyard            ", white);
    centred(frame, middle + 2, "Esc   Quit               ", darkGrey);
}

void drawGraveyard(console::ScreenBuffer& frame, const std::vector<RunRecord>& ranked,
    const std::vector<std::string>& notes)
{
    frame.clear();
    frame.text(4, 1, "THE GRAVEYARD", yellow);
    frame.text(22, 1, "deepest floor, then level, then gold", darkGrey);

    constexpr int top = 3;
    frame.text(4, top,
        column("#", 5) + column("Floor", 7) + column("Level", 7) + column("Gold", 8) + column("Class", 10)
            + column("Race", 10) + column("Killed by", 22) + "Seed",
        darkGrey);
    // Leave room for the notes and the key hint at the foot of the screen.
    const int maxRows = layout::screen.height - top - 6;
    if (ranked.empty()) {
        frame.text(4, top + 2, "No runs yet. The dungeon awaits.", grey);
    }
    for (int i = 0; i < static_cast<int>(ranked.size()) && i < maxRows; ++i) {
        const RunRecord& run = ranked[static_cast<std::size_t>(i)];
        const auto orDash = [](const std::string& text) { return text.empty() ? std::string{"-"} : text; };
        frame.text(4, top + 1 + i,
            column(std::to_string(i + 1), 5) + column(std::to_string(run.deepestFloor), 7)
                + column(std::to_string(run.level), 7) + column(std::to_string(run.gold), 8)
                + column(orDash(run.className), 10) + column(orDash(run.raceName), 10) + column(orDash(run.killer), 22)
                + (run.seed ? std::to_string(*run.seed) : std::string{"-"}),
            i == 0 ? yellow : white);
    }

    const int footer = layout::screen.height - 2;
    if (!notes.empty()) {
        const std::string summary = std::to_string(notes.size()) + " damaged line" + (notes.size() == 1 ? "" : "s")
            + " in the graveyard file skipped (first: " + notes.front() + ")";
        frame.text(4, footer - 2, summary.substr(0, 112), grey);
    }
    frame.text(4, footer, "S: new run with a seed (type one shown here to replay it)   Esc: back", darkGrey);
}

void drawCharacterCreation(console::ScreenBuffer& frame, const CreationView& creation, std::uint64_t seed,
    const std::vector<std::string>& messages)
{
    frame.clear();
    frame.text(4, 1, "CREATE YOUR CHARACTER", yellow);
    frame.text(40, 1, "Seed " + std::to_string(seed), darkGrey);

    // The rolls: every die, the dropped one dimmed, then the total and the score with bonuses.
    frame.text(4, 3, "Ability scores: 4d6, lowest die dropped", darkGrey);
    for (std::size_t i = 0; i < creation.rolls.size(); ++i) {
        const AbilityRoll& roll = creation.rolls[i];
        const int row = 4 + static_cast<int>(i);
        frame.text(4, row, abilityNames[i], white);
        for (std::size_t die = 0; die < roll.dice.size(); ++die) {
            const bool dropped = static_cast<int>(die) == roll.dropped;
            frame.text(10 + static_cast<int>(die) * 3, row, std::to_string(roll.dice[die]), dropped ? darkGrey : white);
        }
        const int score = scoreOf(creation.scores, abilities[i]);
        const int bonus = score - roll.total;
        std::string line = "= " + column(std::to_string(roll.total), 3);
        line += bonus != 0 ? column(signedNumber(bonus) + " race", 8) : column("", 8);
        line += "-> " + column(std::to_string(score), 3) + "(" + signedNumber(abilityModifier(score)) + ")";
        frame.text(23, row, line, white);
    }

    drawOptions(frame, 11, "Class (1-" + std::to_string(creation.classes.size()) + ")", creation.classes,
        creation.chosenClass, '1');
    const char lastRace = static_cast<char>('A' + static_cast<int>(creation.races.size()) - 1);
    drawOptions(frame, 17, std::string{"Race (A-"} + lastRace + ")", creation.races, creation.chosenRace, 'A');

    if (creation.preview) {
        const PlayerCharacter& hero = *creation.preview;
        frame.text(4, 23, "Your " + hero.raceName + " " + hero.className + " at level 1", darkGrey);
        frame.text(4, 24,
            "HP " + std::to_string(hero.maxHitPoints) + "   AC " + std::to_string(hero.armourClass) + "   Proficiency "
                + signedNumber(hero.proficiencyBonus) + "   Speed " + std::to_string(hero.speed) + " ft",
            white);
        std::string gear = hero.weapon.name + " (" + toString(hero.weapon.damage) + ")";
        for (const std::string* worn : {&hero.armourName, &hero.offHandName}) {
            if (!worn->empty()) {
                gear += ", " + *worn;
            }
        }
        for (const std::string& item : hero.pack) {
            gear += ", " + item;
        }
        frame.text(4, 25, gear.substr(0, 112), grey);
        frame.text(4, 26, (hero.trait.name + ": " + hero.trait.description).substr(0, 112), grey);
    }

    frame.text(4, 28, "Enter: begin the run   Esc: back to the title", darkGrey);

    // The last few log lines (e.g. "Choose a class and a race first.").
    const ScreenRect& log = layout::messageLog;
    const std::vector<std::string> shown = recentMessages(messages, 2);
    for (std::size_t i = 0; i < shown.size(); ++i) {
        frame.text(log.left + 1, log.bottom() - 1 - static_cast<int>(shown.size()) + 1 + static_cast<int>(i),
            shown[i].substr(0, 110), grey);
    }
}

} // namespace dungeon::view

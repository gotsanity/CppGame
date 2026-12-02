#pragma once

#include "Core/Abilities.h"
#include "Entities/CharacterBuilder.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace dungeon {

// A finished character choice, for starting a run without the creation screens (tests, or a
// replay): the six scores as rolled (before racial bonuses) and the class and race ids from
// classes.json and races.json.
struct CharacterChoice {
    AbilityScores rolledScores;
    std::string classId;
    std::string raceId;
    // Expertise (5e Rogue, chosen at level 1): the skills whose proficiency bonus counts twice.
    // Empty keeps the class's default; otherwise exactly as many as the class gives, all from
    // its proficient skills (createCharacter throws std::invalid_argument if not).
    std::vector<Skill> expertise;
};

// Tag for Game's constructor: start the run in character creation (GameMode::CharacterCreation)
// instead of with a ready-made character.
struct StartCharacterCreation {};

// One class or race the player can pick, as the creation screen lists it.
struct CreationOption {
    std::string id;      // what ChooseClassCommand / ChooseRaceCommand take
    std::string name;    // "Fighter", "Elf"
    std::string summary; // one line: "d10 hit die; saves STR, CON; Longsword, Chain mail, Shield"
};

// The character-creation screen's state (Snapshot::creation, in CharacterCreation mode only).
struct CreationView {
    // The six 4d6-drop-lowest rolls, STR, DEX, CON, INT, WIS, CHA in that order.
    std::array<AbilityRoll, 6> rolls{};
    std::vector<CreationOption> classes;
    std::vector<CreationOption> races;
    std::optional<std::string> chosenClass; // ids, once picked
    std::optional<std::string> chosenRace;
    // The rolled scores plus the chosen race's bonuses (just the rolls until a race is chosen).
    AbilityScores scores;
    // The level-1 character the current choices make; set once both class and race are chosen.
    std::optional<PlayerCharacter> preview;
    // The preview's starting gear by name: "Longsword, Chain Mail, Shield; pack: Light Crossbow, ..."
    std::string previewGear;
};

} // namespace dungeon

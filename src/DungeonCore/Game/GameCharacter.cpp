// Game's character side: starting a run with a ready-made character or in character creation,
// the creation commands, and the racial trait effects Game applies. The rules for building a
// character (racial bonuses, level-1 HP/AC/proficiency) are in Entities/CharacterBuilder.h.

#include "Game/Game.h"

#include "Entities/CharacterBuilder.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

namespace dungeon {

namespace {

constexpr std::array<Ability, 6> abilityOrder{
    Ability::Strength, Ability::Dexterity, Ability::Constitution,
    Ability::Intelligence, Ability::Wisdom, Ability::Charisma,
};

const char* shortName(Ability ability)
{
    switch (ability) {
    case Ability::Strength: return "STR";
    case Ability::Dexterity: return "DEX";
    case Ability::Constitution: return "CON";
    case Ability::Intelligence: return "INT";
    case Ability::Wisdom: return "WIS";
    case Ability::Charisma: return "CHA";
    }
    return "?";
}

// "d10 hit die; saves STR, CON; Longsword, Chain Mail, Shield" (the gear it starts wearing)
std::string summarise(const ClassDefinition& definition, const std::vector<ItemDefinition>& items)
{
    std::string saves;
    for (const Ability save : definition.savingThrows) {
        saves += (saves.empty() ? "" : ", ") + std::string{shortName(save)};
    }
    std::string kit;
    for (const std::size_t item : definition.startingGear.equipped) {
        kit += (kit.empty() ? "" : ", ") + items[item].name;
    }
    return "d" + std::to_string(definition.hitDie) + " hit die; saves " + saves + "; " + kit;
}

// "Longsword, Chain Mail, Shield; pack: Light Crossbow, 20 x Crossbow Bolt"
std::string describeGear(const StartingGear& gear, const std::vector<ItemDefinition>& items)
{
    std::string text;
    for (const std::size_t item : gear.equipped) {
        text += (text.empty() ? "" : ", ") + items[item].name;
    }
    std::string pack;
    for (const StartingItem& carried : gear.items) {
        pack += (pack.empty() ? "" : ", ")
            + (carried.quantity > 1 ? std::to_string(carried.quantity) + " x " : std::string{})
            + items[carried.item].name;
    }
    return pack.empty() ? text : text + "; pack: " + pack;
}

// "+2 CON, +1 WIS; speed 25; Dwarven Resilience: Resistant to poison."
std::string summarise(const RaceDefinition& definition)
{
    std::string bonuses;
    for (const Ability ability : abilityOrder) {
        const int bonus = scoreOf(definition.abilityBonuses, ability);
        if (bonus != 0) {
            bonuses += (bonuses.empty() ? "" : ", ") + std::string{bonus > 0 ? "+" : ""} + std::to_string(bonus) + " "
                + shortName(ability);
        }
    }
    return bonuses + "; speed " + std::to_string(definition.speed) + "; " + definition.trait.name + ": "
        + definition.trait.description;
}

AbilityScores scoresFrom(const std::array<AbilityRoll, 6>& rolls)
{
    return AbilityScores{rolls[0].total, rolls[1].total, rolls[2].total, rolls[3].total, rolls[4].total,
        rolls[5].total};
}

} // namespace

Game::Game(std::unique_ptr<RandomSource> random, ContentSet content, const CharacterChoice& choice)
    : Game{std::move(random), std::move(content), nullptr}
{
    createCharacter(choice);
}

Game::Game(std::unique_ptr<RandomSource> random, ContentSet content, StartCharacterCreation)
    : Game{std::move(random), std::move(content), nullptr}
{
    if (content_.classes.empty() || content_.races.empty()) {
        throw std::invalid_argument{"character creation needs at least one class and one race"};
    }
    CreationView creation;
    for (AbilityRoll& roll : creation.rolls) {
        roll = rollAbilityScore(*random_);
    }
    for (const ClassDefinition& definition : content_.classes) {
        creation.classes.push_back({definition.id, definition.name, summarise(definition, content_.items)});
    }
    for (const RaceDefinition& definition : content_.races) {
        creation.races.push_back({definition.id, definition.name, summarise(definition)});
    }
    creation.scores = scoresFrom(creation.rolls);
    creation_ = std::move(creation);
    mode_ = GameMode::CharacterCreation;
}

const ClassDefinition* Game::findClass(std::string_view id) const
{
    const auto found = std::find_if(content_.classes.begin(), content_.classes.end(),
        [&](const ClassDefinition& definition) { return definition.id == id; });
    return found == content_.classes.end() ? nullptr : &*found;
}

const RaceDefinition* Game::findRace(std::string_view id) const
{
    const auto found = std::find_if(content_.races.begin(), content_.races.end(),
        [&](const RaceDefinition& definition) { return definition.id == id; });
    return found == content_.races.end() ? nullptr : &*found;
}

void Game::createCharacter(const CharacterChoice& choice)
{
    const ClassDefinition* characterClass = findClass(choice.classId);
    if (characterClass == nullptr) {
        throw std::invalid_argument{"unknown class id: " + choice.classId};
    }
    const RaceDefinition* race = findRace(choice.raceId);
    if (race == nullptr) {
        throw std::invalid_argument{"unknown race id: " + choice.raceId};
    }
    PlayerCharacter character = buildCharacter(choice.rolledScores, *characterClass, *race);
    if (!choice.expertise.empty()) {
        if (choice.expertise.size() != characterClass->expertise.size()) {
            throw std::invalid_argument{characterClass->name + " gets " + std::to_string(characterClass->expertise.size())
                + " Expertise skills, not " + std::to_string(choice.expertise.size())};
        }
        for (const Skill skill : choice.expertise) {
            if (std::find(character.skillProficiencies.begin(), character.skillProficiencies.end(), skill)
                == character.skillProficiencies.end()) {
                throw std::invalid_argument{"Expertise needs proficiency in " + std::string{skillInfo(skill).name}};
            }
        }
        character.expertise = choice.expertise;
    }
    setPlayerCharacter(outfitted(std::move(character), *characterClass));
    for (const StartingItem& carried : characterClass->startingGear.items) {
        inventory_.add(Item{carried.item, carried.quantity}, content_.items[carried.item]);
    }
    revealAroundPlayer(); // a larger reveal radius applies from where the player stands
    if (mode_ == GameMode::CharacterCreation) {
        creation_.reset();
        mode_ = GameMode::Exploration;
    }
}

void Game::handle(const ChooseClassCommand& command)
{
    if (findClass(command.classId) == nullptr) {
        log_.add("There is no such class.");
        return;
    }
    creation_->chosenClass = command.classId;
    updateCreationPreview();
}

void Game::handle(const ChooseRaceCommand& command)
{
    if (findRace(command.raceId) == nullptr) {
        log_.add("There is no such race.");
        return;
    }
    creation_->chosenRace = command.raceId;
    updateCreationPreview();
}

void Game::updateCreationPreview()
{
    const AbilityScores rolled = scoresFrom(creation_->rolls);
    const RaceDefinition* race = creation_->chosenRace ? findRace(*creation_->chosenRace) : nullptr;
    const ClassDefinition* characterClass = creation_->chosenClass ? findClass(*creation_->chosenClass) : nullptr;
    creation_->scores = race != nullptr ? applyRacialBonuses(rolled, *race) : rolled;
    creation_->preview.reset();
    creation_->previewGear.clear();
    if (race != nullptr && characterClass != nullptr) {
        creation_->preview = outfitted(buildCharacter(rolled, *characterClass, *race), *characterClass);
        creation_->previewGear = describeGear(characterClass->startingGear, content_.items);
    }
}

void Game::handle(const ConfirmCharacterCommand&)
{
    if (!creation_->chosenClass || !creation_->chosenRace) {
        log_.add("Choose a class and a race first.");
        return;
    }
    createCharacter({scoresFrom(creation_->rolls), *creation_->chosenClass, *creation_->chosenRace});
    const bool vowel = character_.raceName.find_first_of("AEIOU") == 0;
    log_.add(std::string{"You are "} + (vowel ? "an " : "a ") + character_.raceName + " " + character_.className + ".");
}

int Game::detectionRadiusAgainstPlayer(const Monster& monster) const
{
    return std::max(0, definitionOf(monster).detectionRadius - character_.trait.detectionRangeBonus);
}

} // namespace dungeon

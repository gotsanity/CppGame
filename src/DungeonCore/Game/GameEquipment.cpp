// Game's equipment orchestration: equipping, unequipping and dropping worn gear, starting gear,
// and the derived AC. The rules (which slot takes what, AC and attack maths) are in
// Items/Equipment.h and Combat/PlayerGear.h; this file wires them to the game state and the log.

#include "Game/Game.h"

#include "Combat/PlayerGear.h"
#include "Items/Equipment.h"

#include <algorithm>
#include <string>

namespace dungeon {

void Game::refreshArmourClass()
{
    character_.armourClass = playerArmourClass(character_, content_.items);
}

PlayerCharacter Game::outfitted(PlayerCharacter character, const ClassDefinition& characterClass) const
{
    // The loader checked that each piece fits its default slot beside the ones before it.
    for (const std::size_t item : characterClass.startingGear.equipped) {
        if (const std::optional<EquipmentSlot> slot = defaultSlotFor(content_.items[item], character.equipment)) {
            character.equipment.in(*slot) = Item{item, 1};
        }
    }
    character.armourClass = playerArmourClass(character, content_.items);
    return character;
}

std::vector<EquippedItem> Game::equipmentView() const
{
    std::vector<EquippedItem> view;
    for (const EquipmentSlot slot : allEquipmentSlots) {
        std::string name;
        if (const std::optional<Item>& item = character_.equipment.in(slot)) {
            const ItemDefinition& definition = content_.items[item->definition];
            name = definition.name;
            if (definition.weapon && definition.weapon->ranged) { // "Shortbow (20)": ammo left
                const std::size_t ammo = definition.weapon->ranged->ammoItem;
                int count = 0;
                for (const Item& carried : inventory_.slots()) {
                    count += carried.definition == ammo ? carried.quantity : 0;
                }
                name += " (" + std::to_string(count) + ")";
            }
        }
        view.push_back({std::string{nameOf(slot)}, std::move(name)});
    }
    return view;
}

bool Game::canChangeGear(EquipmentSlot slot)
{
    if (paused_ || mode_ == GameMode::Dead || mode_ == GameMode::CharacterCreation
        || (mode_ == GameMode::Combat && !isPlayersTurn())) {
        return false;
    }
    if (mode_ == GameMode::Combat && slot == EquipmentSlot::Armour) {
        log_.add("You can't change armour in the middle of a fight.");
        return false;
    }
    return true;
}

void Game::handle(const EquipCommand& command)
{
    if (paused_ || mode_ == GameMode::Dead || (mode_ == GameMode::Combat && !isPlayersTurn())) {
        return;
    }
    if (!inventory_.isValidSlot(command.slot)) {
        log_.add("There is nothing in that slot.");
        return;
    }
    const Item chosen = inventory_.at(command.slot);
    const ItemDefinition& definition = content_.items[chosen.definition];
    const std::optional<EquipmentSlot> slot =
        command.to ? command.to : defaultSlotFor(definition, character_.equipment);
    if (!slot) {
        log_.add("You can't equip the " + definition.name + ".");
        return;
    }
    if (!canChangeGear(*slot)) {
        return;
    }
    if (const std::string problem = equipProblem(definition, *slot, character_.equipment, content_.items);
        !problem.empty()) {
        log_.add(problem);
        return;
    }
    const std::optional<Item> previous = character_.equipment.in(*slot);
    // Taking the last of a stack frees its slot for the piece coming off; otherwise check room.
    if (previous && chosen.quantity > 1 && !inventory_.canAdd(*previous, content_.items[previous->definition])) {
        log_.add("Your pack is full: there is no room for the " + content_.items[previous->definition].name + ".");
        return;
    }
    Item taken = inventory_.take(command.slot, 1);
    std::string line = "You equip the " + definition.name;
    if (previous) {
        inventory_.add(*previous, content_.items[previous->definition]);
        line += " in place of the " + content_.items[previous->definition].name;
    }
    character_.equipment.in(*slot) = taken;
    refreshArmourClass();
    log_.add(line + ".");
}

void Game::handle(const UnequipCommand& command)
{
    if (!canChangeGear(command.slot)) {
        return;
    }
    const std::optional<Item> worn = character_.equipment.in(command.slot);
    if (!worn) {
        log_.add("Your " + std::string{nameOf(command.slot)} + " slot is empty.");
        return;
    }
    const ItemDefinition& definition = content_.items[worn->definition];
    if (!inventory_.add(*worn, definition)) {
        log_.add("Your pack is full: you keep the " + definition.name + ".");
        return;
    }
    character_.equipment.in(command.slot).reset();
    refreshArmourClass();
    log_.add("You put the " + definition.name + " in your pack.");
}

void Game::handle(const DropEquippedCommand& command)
{
    if (!canChangeGear(command.slot)) {
        return;
    }
    const std::optional<Item> worn = character_.equipment.in(command.slot);
    if (!worn) {
        log_.add("Your " + std::string{nameOf(command.slot)} + " slot is empty.");
        return;
    }
    character_.equipment.in(command.slot).reset();
    refreshArmourClass();
    addFloorItem(player_, *worn);
    log_.add("You drop the " + content_.items[worn->definition].name + ".");
}

} // namespace dungeon

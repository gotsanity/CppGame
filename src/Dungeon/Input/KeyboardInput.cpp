#include "Input/KeyboardInput.h"

#include <windows.h>

namespace dungeon::input {

namespace {

bool isDown(int virtualKey)
{
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

bool isDiagonal(Direction direction)
{
    const Position offset = offsetOf(direction);
    return offset.x != 0 && offset.y != 0;
}

} // namespace

KeyboardInput::KeyboardInput(std::chrono::milliseconds chordWindow)
    : chordWindow_{chordWindow}
{
    sent_.emplace(std::nullopt); // nothing held at start
}

std::vector<Command> KeyboardInput::poll(Clock::time_point now)
{
    std::vector<Command> commands;
    inventoryKeys_.clear();
    shopKeys_.clear();

    // One-shot keys: a command on each press, nothing while held.
    const auto pressed = [](Key& key) { return wasPressed(key); };

    if (inventoryOpen_) {
        pollInventoryScreen(commands);
        return commands;
    }
    if (shopOpen_) {
        pollShopScreen(commands);
        return commands;
    }
    if (targeting_) {
        pollTargeting(commands);
        return commands;
    }
    if (movementSuspended_) {
        // Back from the inventory screen: resolve whatever WASD keys are held afresh.
        movementSuspended_ = false;
        sent_.reset();
        settlingSince_ = now - chordWindow_;
    }

    if (pressed(escape_)) {
        quit_ = true;
    }
    if (pressed(inventory_)) {
        inventoryKeys_.push_back(InventoryKey::Toggle);
    }
    if (pressed(pickUp_)) {
        commands.emplace_back(PickUpCommand{});
    }

    const bool pauseDown = isDown(pause_.virtualKey);
    if (pauseDown && !pause_.down) {
        commands.emplace_back(PauseCommand{});
        // The facade drops the held move on pause; re-send whatever is held next time it settles.
        sent_.reset();
        settlingSince_ = now - chordWindow_;
    }
    pause_.down = pauseDown;

    if (pressed(descend_)) {
        commands.emplace_back(DescendCommand{});
    }
    if (pressed(shortRest_)) {
        commands.emplace_back(ShortRestCommand{}); // the facade decides whether resting is allowed
    }
    if (pressed(attack_)) {
        commands.emplace_back(TargetAttackCommand{}); // asks for a target when there is a choice
    }
    if (pressed(endTurn_)) {
        commands.emplace_back(EndTurnCommand{});
    }
    if (pressed(bonusAttack_)) {
        commands.emplace_back(TargetAttackCommand{Hand::Off});
    }
    if (pressed(secondWind_)) {
        commands.emplace_back(SecondWindCommand{});
    }
    if (pressed(actionSurge_)) {
        commands.emplace_back(ActionSurgeCommand{});
    }
    if (pressed(hide_)) {
        commands.emplace_back(CunningActionCommand{CunningAction::Hide});
    }
    if (pressed(dash_)) {
        commands.emplace_back(CunningActionCommand{CunningAction::Dash});
    }

    bool changed = false;
    for (Key& key : wasd_) {
        const bool down = isDown(key.virtualKey);
        changed = changed || down != key.down;
        key.down = down;
    }
    if (changed) {
        settlingSince_ = now;
    }

    if (settlingSince_) {
        // A chord is complete as soon as it forms; anything else waits out the window, so a
        // second key (or a staggered release of a chord) still has time to arrive.
        const std::optional<Direction> direction = heldDirection();
        const bool settled = (direction && isDiagonal(*direction)) || now - *settlingSince_ >= chordWindow_;
        if (settled) {
            emitIfChanged(direction, commands);
            settlingSince_.reset();
        }
    }

    return commands;
}

bool KeyboardInput::wasPressed(Key& key)
{
    const bool down = isDown(key.virtualKey);
    const bool wasUp = !key.down;
    key.down = down;
    return down && wasUp;
}

void KeyboardInput::suspendMovement(std::vector<Command>& commands)
{
    if (!movementSuspended_) {
        movementSuspended_ = true;
        settlingSince_.reset();
        emitIfChanged(std::nullopt, commands);
    }
}

void KeyboardInput::pollShopScreen(std::vector<Command>& commands)
{
    suspendMovement(commands);
    if (wasPressed(escape_)) {
        shopKeys_.push_back(ShopKey::Leave);
    }
    if (wasPressed(wasd_[0])) {
        shopKeys_.push_back(ShopKey::Up);
    }
    if (wasPressed(wasd_[2])) {
        shopKeys_.push_back(ShopKey::Down);
    }
    // Two presses in one poll would cancel out, so either key switches once.
    const bool left = wasPressed(wasd_[1]);
    const bool right = wasPressed(wasd_[3]);
    if (left || right) {
        shopKeys_.push_back(ShopKey::SwitchList);
    }
    if (wasPressed(use_)) {
        shopKeys_.push_back(ShopKey::Confirm);
    }
}

void KeyboardInput::pollTargeting(std::vector<Command>& commands)
{
    suspendMovement(commands);
    if (wasPressed(tab_)) {
        const bool shift = isDown(0x10); // VK_SHIFT
        commands.emplace_back(shift ? Command{PreviousTargetCommand{}} : Command{NextTargetCommand{}});
    }
    if (wasPressed(enter_)) {
        commands.emplace_back(ConfirmTargetCommand{});
    }
    if (wasPressed(escape_)) {
        commands.emplace_back(CancelTargetingCommand{});
    }
    const bool pauseDown = isDown(pause_.virtualKey);
    if (pauseDown && !pause_.down) {
        commands.emplace_back(PauseCommand{});
    }
    pause_.down = pauseDown;
}

void KeyboardInput::pollInventoryScreen(std::vector<Command>& commands)
{
    suspendMovement(commands); // the screen takes over WASD
    if (wasPressed(inventory_) || wasPressed(escape_)) {
        inventoryKeys_.push_back(InventoryKey::Toggle);
    }
    if (wasPressed(wasd_[0])) {
        inventoryKeys_.push_back(InventoryKey::Up);
    }
    if (wasPressed(wasd_[2])) {
        inventoryKeys_.push_back(InventoryKey::Down);
    }
    wasPressed(wasd_[1]); // A and D do nothing here, but keep their state current
    wasPressed(wasd_[3]);
    if (wasPressed(use_)) {
        inventoryKeys_.push_back(InventoryKey::Use);
    }
    if (wasPressed(drop_)) {
        inventoryKeys_.push_back(InventoryKey::Drop);
    }
    if (wasPressed(offHand_)) {
        inventoryKeys_.push_back(InventoryKey::EquipOffHand);
    }
    for (std::size_t i = 0; i < unequip_.size(); ++i) {
        if (wasPressed(unequip_[i])) {
            inventoryKeys_.push_back(
                static_cast<InventoryKey>(static_cast<int>(InventoryKey::Unequip1) + static_cast<int>(i)));
        }
    }
}

std::optional<Direction> KeyboardInput::heldDirection() const
{
    const int dy = (wasd_[2].down ? 1 : 0) - (wasd_[0].down ? 1 : 0);
    const int dx = (wasd_[3].down ? 1 : 0) - (wasd_[1].down ? 1 : 0);
    for (Direction direction : {Direction::North, Direction::NorthEast, Direction::East, Direction::SouthEast,
             Direction::South, Direction::SouthWest, Direction::West, Direction::NorthWest}) {
        if (offsetOf(direction) == Position{dx, dy}) {
            return direction;
        }
    }
    return std::nullopt;
}

void KeyboardInput::emitIfChanged(std::optional<Direction> direction, std::vector<Command>& commands)
{
    if (sent_ && *sent_ == direction) {
        return;
    }
    if (direction) {
        commands.emplace_back(MoveCommand{*direction});
    }
    else {
        commands.emplace_back(StopMovingCommand{});
    }
    sent_.emplace(direction);
}

} // namespace dungeon::input

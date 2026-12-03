#pragma once

#include "Game/Command.h"

#include <array>
#include <chrono>
#include <optional>
#include <vector>

namespace dungeon::input {

// Turns key states into facade commands by polling the keyboard (key-state polling, so OS
// key-repeat never matters). Poll it often (every few ms) so chords resolve promptly.
//
// WASD resolve to one of eight directions: two keys pressed within the chord window give a
// diagonal. The facade only ever sees the result: MoveCommand when the held direction changes
// (the facade repeats it at the movement interval), StopMovingCommand when all keys are released.
// P toggles pause; the '.'/'>' key descends; F attacks (choosing a target when more than one is
// valid, see setTargeting); Space ends the turn in combat; B makes the off-hand (bonus action)
// attack, choosing likewise; G picks up; R takes the floor's short rest (hit dice until HP is
// full); I opens the inventory screen; Esc requests quit. (C, the casting menu, and T, Turn
// Undead, are read through the menu input in main.cpp, like U and Y.)
//
// While the inventory screen is open (setInventoryOpen), WASD don't move: W/S, E (use or
// equip), R (equip in the off hand), X (drop), 1-7 (unequip that equipment slot) and I/Esc
// (close) come out as InventoryKeys for the screen to act on instead.
enum class InventoryKey {
    Toggle, // open or close the screen
    Up,
    Down,
    Use,
    Drop,
    EquipOffHand,
    Unequip1, // Unequip1 + n unequips equipment slot n (EquipmentSlot order), n = 0..6
    Unequip2,
    Unequip3,
    Unequip4,
    Unequip5,
    Unequip6,
    Unequip7,
};

// While trading (setShopOpen), WASD don't move either: W/S pick a line, A/D switch between the
// buy and sell lists, E buys or sells, Esc leaves the merchant.
enum class ShopKey {
    Up,
    Down,
    SwitchList,
    Confirm,
    Leave,
};

class KeyboardInput {
public:
    using Clock = std::chrono::steady_clock;

    explicit KeyboardInput(std::chrono::milliseconds chordWindow);

    // Reads the keyboard; returns the commands produced since the last poll.
    std::vector<Command> poll(Clock::time_point now);
    // The inventory-screen keys pressed during the last poll.
    const std::vector<InventoryKey>& inventoryKeys() const { return inventoryKeys_; }
    void setInventoryOpen(bool open) { inventoryOpen_ = open; }
    // The shop-screen keys pressed during the last poll.
    const std::vector<ShopKey>& shopKeys() const { return shopKeys_; }
    void setShopOpen(bool open) { shopOpen_ = open; }
    // While the game is targeting (Snapshot::targeting), WASD don't move: Tab / Shift+Tab pick the
    // next / previous target, Enter confirms, Esc cancels (instead of quitting), P pauses.
    void setTargeting(bool targeting) { targeting_ = targeting; }

    bool quitRequested() const { return quit_; }

private:
    struct Key {
        int virtualKey;
        bool down = false;
    };

    // The direction the currently held WASD keys spell, if any (opposite keys cancel out).
    std::optional<Direction> heldDirection() const;
    void emitIfChanged(std::optional<Direction> direction, std::vector<Command>& commands);
    // True on the poll the key goes down (updates its state).
    static bool wasPressed(Key& key);
    void pollInventoryScreen(std::vector<Command>& commands);
    void pollShopScreen(std::vector<Command>& commands);
    void pollTargeting(std::vector<Command>& commands);
    // A screen (inventory, shop) is taking over WASD: stop any held move first.
    void suspendMovement(std::vector<Command>& commands);

    std::chrono::milliseconds chordWindow_;
    std::array<Key, 4> wasd_{{{'W'}, {'A'}, {'S'}, {'D'}}};
    Key pause_{'P'};
    Key descend_{0xBE}; // VK_OEM_PERIOD: the '.' / '>' key, with or without Shift
    Key attack_{'F'};
    Key endTurn_{0x20}; // VK_SPACE
    Key pickUp_{'G'};
    Key shortRest_{'R'}; // short rest: spends hit dice until HP is full
    Key inventory_{'I'};
    Key escape_{0x1B}; // VK_ESCAPE
    Key use_{'E'};
    Key drop_{'X'};
    Key offHand_{'R'};
    Key bonusAttack_{'B'};
    Key secondWind_{'H'};  // Fighter: Second Wind
    Key actionSurge_{'Q'}; // Fighter: Action Surge
    Key hide_{'K'}; // Rogue Cunning Action: Hide (sneaK)
    Key dash_{'J'}; // Rogue Cunning Action: Dash
    std::array<Key, 7> unequip_{{{'1'}, {'2'}, {'3'}, {'4'}, {'5'}, {'6'}, {'7'}}};
    bool inventoryOpen_ = false;
    bool shopOpen_ = false;
    bool targeting_ = false;
    Key tab_{0x09};   // VK_TAB
    Key enter_{0x0D}; // VK_RETURN
    std::vector<ShopKey> shopKeys_;
    bool movementSuspended_ = false; // the inventory screen took over WASD
    std::vector<InventoryKey> inventoryKeys_;

    // When the held key set last changed, while its direction is still being settled.
    std::optional<Clock::time_point> settlingSince_;
    // The last direction sent to the facade; nullopt-in-optional means "sent StopMoving",
    // an empty outer optional means "unknown" (forces the next resolution to be sent).
    std::optional<std::optional<Direction>> sent_;
    bool quit_ = false;
};

} // namespace dungeon::input

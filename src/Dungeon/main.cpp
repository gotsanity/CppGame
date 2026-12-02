// Dungeon: the console executable. Owns the Win32 renderer, keyboard input, the fixed-rate main
// loop, and the title screen with seed entry. It turns keys into commands and draws the Game
// facade's snapshot; no game rules here.

#include "Console/ConsoleRenderer.h"
#include "Console/ScreenBuffer.h"
#include "Core/SeededRandom.h"
#include "Data/ContentError.h"
#include "Data/ContentLoader.h"
#include "Entities/FightingStyle.h"
#include "Display/ScreenLayout.h"
#include "Game/Game.h"
#include "Game/Settings.h"
#include "Graveyard/Graveyard.h"
#include "Graveyard/GraveyardRecorder.h"
#include "Input/KeyboardInput.h"
#include "Input/MenuInput.h"
#include "View/GameView.h"
#include "View/MenuView.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <windows.h>

namespace {

constexpr int screenWidth = dungeon::layout::screen.width;
constexpr int screenHeight = dungeon::layout::screen.height;
// The keyboard is polled much more often than the simulation ticks, so chords resolve promptly.
constexpr std::chrono::milliseconds inputPollInterval{5};

std::uint64_t freshSeed()
{
    return static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
}

// The folder Dungeon.exe is in (the working directory if that can't be found).
std::filesystem::path exeDirectory()
{
    std::wstring path(MAX_PATH, L'\0');
    while (true) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) {
            return "."; // fall back to the working directory
        }
        if (length < path.size()) {
            path.resize(length);
            return std::filesystem::path{path}.parent_path();
        }
        path.resize(path.size() * 2);
    }
}

// The game data lives in data\ next to Dungeon.exe (the build copies the repo's data\ there).
std::filesystem::path dataDirectory()
{
    return exeDirectory() / "data";
}

// Finished runs are appended to graveyard.jsonl next to Dungeon.exe.
std::filesystem::path graveyardPath()
{
    return exeDirectory() / "graveyard.jsonl";
}

// The graveyard view's contents, read from the file each time the view is opened.
struct GraveyardScreen {
    std::vector<dungeon::RunRecord> ranked;
    std::vector<std::string> notes;
};

// The title screen's state: the plain menu, a seed being typed, or the graveyard.
struct Title {
    std::optional<std::string> seedEntry;
    std::optional<GraveyardScreen> graveyard;
    std::string graveyardError; // set if a run couldn't be written to the graveyard
};

// Appends the run to the graveyard once it has ended (the recorder writes it only once). A write
// failure is remembered for the graveyard view and stops further attempts for this run.
void recordIfFinished(std::optional<dungeon::GraveyardRecorder>& recorder, const dungeon::Snapshot& snapshot,
    Title& title)
{
    if (!recorder) {
        return;
    }
    try {
        recorder->recordIfFinished(snapshot);
    }
    catch (const std::exception& error) {
        title.graveyardError = error.what();
        recorder.reset();
    }
}

GraveyardScreen openGraveyard(const std::string& writeError)
{
    dungeon::GraveyardContents contents = dungeon::readGraveyard(graveyardPath());
    GraveyardScreen screen{dungeon::rankHighScores(std::move(contents.records)), std::move(contents.notes)};
    if (!writeError.empty()) {
        screen.notes.insert(screen.notes.begin(), writeError);
    }
    return screen;
}

// One title-screen key. Returns the seed to start a run with, once one is chosen.
std::optional<std::uint64_t> handleTitleKey(Title& title, int key, bool& quit)
{
    using dungeon::input::MenuInput;
    if (title.graveyard && !title.seedEntry) {
        if (key == 'S') {
            title.seedEntry.emplace();
        }
        if (key == MenuInput::escape) {
            title.graveyard.reset();
        }
        return std::nullopt;
    }
    if (!title.seedEntry) {
        if (key == 'N') {
            return freshSeed();
        }
        if (key == 'S') {
            title.seedEntry.emplace();
        }
        if (key == 'G') {
            title.graveyard = openGraveyard(title.graveyardError);
        }
        if (key == MenuInput::escape) {
            quit = true;
        }
        return std::nullopt;
    }
    std::string& digits = *title.seedEntry;
    constexpr std::size_t maxDigits = 19; // always fits in 64 bits
    if (key >= '0' && key <= '9' && digits.size() < maxDigits) {
        digits.push_back(static_cast<char>(key));
    }
    else if (key == MenuInput::backspace && !digits.empty()) {
        digits.pop_back();
    }
    else if (key == MenuInput::escape) {
        title.seedEntry.reset();
    }
    else if (key == MenuInput::enter) {
        const std::uint64_t seed = digits.empty() ? freshSeed() : std::stoull(digits);
        title.seedEntry.reset();
        return seed;
    }
    return std::nullopt;
}

// One character-creation key: 1-9 pick a class, A-Z a race (in the order listed), Enter
// confirms. Returns false if the player backs out to the title.
bool handleCreationKey(dungeon::Game& game, const dungeon::CreationView& creation, int key)
{
    using dungeon::input::MenuInput;
    if (key == MenuInput::escape) {
        return false;
    }
    if (key == MenuInput::enter) {
        game.submit(dungeon::ConfirmCharacterCommand{});
    }
    else if (key >= '1' && key <= '9' && static_cast<std::size_t>(key - '1') < creation.classes.size()) {
        game.submit(dungeon::ChooseClassCommand{creation.classes[static_cast<std::size_t>(key - '1')].id});
    }
    else if (key >= 'A' && key <= 'Z' && static_cast<std::size_t>(key - 'A') < creation.races.size()) {
        game.submit(dungeon::ChooseRaceCommand{creation.races[static_cast<std::size_t>(key - 'A')].id});
    }
    return true;
}

// The inventory screen's keys: move the cursor, or use/drop the slot under it.
void handleInventoryKey(dungeon::input::InventoryKey key, dungeon::view::InventoryScreen& screen, dungeon::Game& game)
{
    using dungeon::input::InventoryKey;
    switch (key) {
    case InventoryKey::Toggle: screen.open = !screen.open; break;
    case InventoryKey::Up: --screen.cursor; break;
    case InventoryKey::Down: ++screen.cursor; break;
    case InventoryKey::Use: {
        // E uses a potion, or equips gear in its usual slot.
        const std::vector<dungeon::InventorySlotView> pack = game.snapshot().inventory;
        const bool gear = screen.cursor >= 0 && screen.cursor < static_cast<int>(pack.size())
            && pack[static_cast<std::size_t>(screen.cursor)].equippable;
        if (gear) {
            game.submit(dungeon::EquipCommand{screen.cursor, std::nullopt});
        }
        else {
            game.submit(dungeon::UseItemCommand{screen.cursor});
        }
        break;
    }
    case InventoryKey::Drop: game.submit(dungeon::DropItemCommand{screen.cursor}); break;
    case InventoryKey::EquipOffHand:
        game.submit(dungeon::EquipCommand{screen.cursor, dungeon::EquipmentSlot::OffHand});
        break;
    default: { // Unequip1..Unequip7
        const int slot = static_cast<int>(key) - static_cast<int>(InventoryKey::Unequip1);
        game.submit(dungeon::UnequipCommand{dungeon::allEquipmentSlots[static_cast<std::size_t>(slot)]});
        break;
    }
    }
    screen.clampTo(static_cast<int>(game.snapshot().inventory.size()));
}

// The ability score improvement prompt's keys (see view::AbilityPrompt): U opens/closes it while
// an improvement is pending; 1-6 pick STR..CHA. The facade does the rules (and any refusal).
void handleAbilityPromptKey(int key, dungeon::view::AbilityPrompt& prompt, dungeon::Game& game)
{
    const int points = game.snapshot().stats.pendingAbilityPoints;
    if (key == 'U') {
        prompt = {points > 0 && !prompt.open, -1, false};
        return;
    }
    // Fighter: Y opens the Fighting Style choice (while one is waiting); 1-4 pick a style.
    if (key == 'Y') {
        prompt = {false, -1, game.snapshot().stats.choosingFightingStyle && !prompt.styleOpen};
        return;
    }
    if (prompt.styleOpen) {
        const std::span<const dungeon::FightingStyleOption> styles = dungeon::fightingStyles();
        if (key >= '1' && static_cast<std::size_t>(key - '1') < styles.size()) {
            game.submit(dungeon::ChooseFightingStyleCommand{std::string{styles[static_cast<std::size_t>(key - '1')].id}});
            prompt = {};
        }
        return;
    }
    if (!prompt.open || key < '1' || key > '6') {
        return;
    }
    constexpr dungeon::Ability abilities[]{dungeon::Ability::Strength, dungeon::Ability::Dexterity,
        dungeon::Ability::Constitution, dungeon::Ability::Intelligence, dungeon::Ability::Wisdom,
        dungeon::Ability::Charisma};
    const int pick = key - '1';
    if (points >= 2 && prompt.firstPick < 0) {
        prompt.firstPick = pick;
        return;
    }
    if (points >= 2) {
        game.submit(dungeon::ImproveAbilitiesCommand{abilities[prompt.firstPick], abilities[pick]});
    }
    else {
        game.submit(dungeon::ImproveAbilitiesCommand{abilities[pick], std::nullopt});
    }
    prompt = {};
}

// The casting menu's keys (from the menu input): C toggles it, 1-9 cast that line's spell, 0
// turns the page (a big spellbook), T is Turn Undead. Returns true if it used the key (so the ability prompt doesn't see it too).
bool handleSpellMenuKey(int key, dungeon::view::SpellMenu& menu, dungeon::view::AbilityPrompt& prompt, dungeon::Game& game)
{
    const dungeon::Snapshot snapshot = game.snapshot();
    if (key == 'C') {
        menu.open = snapshot.spellcasting.has_value() && !menu.open;
        menu.page = 0;
        prompt = {};
        return true;
    }
    if (key == 'T') {
        menu.open = false;
        game.submit(dungeon::TurnUndeadCommand{});
        return true;
    }
    if (key == 'U' || key == 'Y' || key == 'I') {
        menu.open = false; // another screen takes over
        return false;
    }
    if (!menu.open || !snapshot.spellcasting || key < '0' || key > '9') {
        return false;
    }
    const int count = static_cast<int>(snapshot.spellcasting->spells.size());
    const int pages = std::max(1, (count + dungeon::view::spellMenuPageSize - 1) / dungeon::view::spellMenuPageSize);
    if (key == '0') {
        menu.page = (menu.page + 1) % pages;
        return true;
    }
    const auto pick = static_cast<std::size_t>((menu.page % pages) * dungeon::view::spellMenuPageSize + (key - '1'));
    if (pick < snapshot.spellcasting->spells.size()) {
        menu.open = false;
        menu.page = 0;
        game.submit(dungeon::CastSpellCommand{snapshot.spellcasting->spells[pick].id});
    }
    return true;
}

// The number of lines on the shop screen's current list.
int shopLines(const dungeon::Snapshot& snapshot, const dungeon::view::ShopScreen& screen)
{
    if (!snapshot.shop) {
        return 0;
    }
    return static_cast<int>(screen.selling ? snapshot.inventory.size() : snapshot.shop->offers.size());
}

// The shop screen's keys: move the cursor, switch lists, buy or sell the line under it, or leave.
void handleShopKey(dungeon::input::ShopKey key, dungeon::view::ShopScreen& screen, dungeon::Game& game)
{
    using dungeon::input::ShopKey;
    switch (key) {
    case ShopKey::Up: --screen.cursor; break;
    case ShopKey::Down: ++screen.cursor; break;
    case ShopKey::SwitchList: screen = {!screen.selling, 0}; break;
    case ShopKey::Confirm:
        if (screen.selling) {
            game.submit(dungeon::SellCommand{screen.cursor});
        }
        else {
            game.submit(dungeon::BuyCommand{screen.cursor});
        }
        break;
    case ShopKey::Leave: game.submit(dungeon::LeaveMerchantCommand{}); break;
    }
    screen.clampTo(shopLines(game.snapshot(), screen));
}

void run()
{
    using clock = std::chrono::steady_clock;

    // Loaded before the renderer takes over the console, so a ContentError prints readably.
    const dungeon::ContentSet content = dungeon::loadContentDirectory(dataDirectory());
    const dungeon::Settings settings = content.settings;
    const std::chrono::nanoseconds tickLength = std::chrono::seconds{1} / settings.ticksPerSecond;
    // If the loop falls this far behind (e.g. the window was dragged), resync instead of catching up.
    const std::chrono::nanoseconds maxLag = tickLength * 5;

    dungeon::console::ConsoleRenderer renderer{screenWidth, screenHeight};
    dungeon::console::ScreenBuffer frame{screenWidth, screenHeight};
    dungeon::input::MenuInput menuInput;
    std::optional<dungeon::input::KeyboardInput> input; // made fresh when a run's character is done
    Title title;
    std::optional<dungeon::Game> game; // empty on the title screen
    std::optional<dungeon::GraveyardRecorder> recorder; // the current run's; empty on the title screen
    std::uint64_t seed = 0;
    bool quit = false;

    dungeon::view::InventoryScreen inventory;
    dungeon::view::AbilityPrompt abilityPrompt;
    dungeon::view::ShopScreen shop;
    dungeon::view::SpellMenu spellMenu;

    auto nextTick = clock::now();
    while (!quit) {
        auto now = clock::now();
        const std::vector<int> menuKeys = menuInput.poll(); // polled every pass so presses stay edges
        if (!game) {
            for (const int key : menuKeys) {
                if (const std::optional<std::uint64_t> chosen = handleTitleKey(title, key, quit)) {
                    seed = *chosen;
                    game.emplace(std::make_unique<dungeon::SeededRandom>(seed), content,
                        dungeon::StartCharacterCreation{});
                    recorder.emplace(graveyardPath());
                    title.graveyard.reset();
                    break;
                }
            }
        }
        else if (!input) {
            // Character creation.
            for (const int key : menuKeys) {
                const dungeon::Snapshot snapshot = game->snapshot();
                if (!snapshot.creation) {
                    break; // confirmed: the run has begun
                }
                if (!handleCreationKey(*game, *snapshot.creation, key)) {
                    game.reset();
                    break;
                }
            }
            if (game && game->snapshot().mode != dungeon::GameMode::CharacterCreation) {
                input.emplace(std::chrono::milliseconds{settings.chordWindowMs});
                inventory = {};
                abilityPrompt = {};
                spellMenu = {};
            }
        }
        else {
            for (const dungeon::Command& command : input->poll(now)) {
                game->submit(command);
            }
            for (const dungeon::input::InventoryKey key : input->inventoryKeys()) {
                handleInventoryKey(key, inventory, *game);
            }
            for (const dungeon::input::ShopKey key : input->shopKeys()) {
                handleShopKey(key, shop, *game);
            }
            input->setInventoryOpen(inventory.open);
            input->setTargeting(game->snapshot().targeting.has_value());
            for (const int key : menuKeys) {
                if (!handleSpellMenuKey(key, spellMenu, abilityPrompt, *game)) {
                    handleAbilityPromptKey(key, abilityPrompt, *game);
                }
            }
            recordIfFinished(recorder, game->snapshot(), title); // before Esc can end a fatal frame
            if (input->quitRequested()) {
                if (game->snapshot().mode != dungeon::GameMode::Dead) {
                    break;
                }
                // After death (the run is already in the graveyard), Esc goes back to the title.
                game.reset();
                input.reset();
                recorder.reset();
            }
        }

        if (now >= nextTick) {
            if (!game) {
                if (title.graveyard && !title.seedEntry) {
                    dungeon::view::drawGraveyard(frame, title.graveyard->ranked, title.graveyard->notes);
                }
                else {
                    dungeon::view::drawTitle(frame, title.seedEntry);
                }
            }
            else {
                game->advanceTicks(1);
                const dungeon::Snapshot snapshot = game->snapshot();
                recordIfFinished(recorder, snapshot, title);
                if (snapshot.creation) {
                    dungeon::view::drawCharacterCreation(frame, *snapshot.creation, seed, game->messages());
                }
                else {
                    inventory.clampTo(static_cast<int>(snapshot.inventory.size()));
                    const bool trading = snapshot.mode == dungeon::GameMode::Merchant;
                    if (!trading) {
                        shop = {}; // the next visit opens on the buy list
                    }
                    shop.clampTo(shopLines(snapshot, shop));
                    if (input) {
                        input->setShopOpen(trading);
                    }
                    dungeon::view::drawGame(frame, snapshot, game->messages(), inventory, shop, abilityPrompt, spellMenu);
                }
            }
            renderer.present(frame);

            nextTick += tickLength;
            now = clock::now();
            if (now - nextTick > maxLag) {
                nextTick = now;
            }
        }
        std::this_thread::sleep_until(std::min(nextTick, now + inputPollInterval));
    }
}

} // namespace

int main()
{
    try {
        run();
        return 0;
    }
    catch (const dungeon::ContentError& error) {
        std::cerr << "Invalid game data: " << error.what() << '\n';
        return 1;
    }
    catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    }
}

#include "Game/Game.h"

#include "Entities/FighterFeatures.h"

#include "Core/SeededRandom.h"
#include "Entities/MonsterPlacement.h"
#include "Magic/Spellcasting.h"
#include "World/FloorGeneratorSelection.h"
#include "World/LineOfSight.h"

#include <cassert>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace dungeon {

namespace {

constexpr int firstDepth = 1;

// The run seed: drawn once from the game's random source, so the game seed fixes every floor.
std::uint64_t drawRunSeed(RandomSource& random)
{
    const auto high = static_cast<std::uint64_t>(random.uniformInt(0, 0x7FFFFFFF));
    const auto low = static_cast<std::uint64_t>(random.uniformInt(0, 0x7FFFFFFF));
    return (high << 31) | low;
}

// The seed of the floor at `depth`: a pure function of the run seed and the depth (a SplitMix64
// finaliser over both), so every floor of a run is reproducible however many random draws the
// floors above it consumed.
std::uint64_t floorSeedFor(std::uint64_t runSeed, int depth)
{
    std::uint64_t z = runSeed + 0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(depth);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

// Monster placement draws from its own stream, derived from the floor seed, so it never shifts
// the run's other random draws and a floor (with its monsters) depends only on run + depth.
constexpr std::uint64_t monsterPlacementStream = 0x6D6F6E7374657273ull; // "monsters"

// New monsters never start within this many squares of the player's start.
constexpr int placementSafeDistance = 10;

constexpr std::array<Direction, 8> allDirections{
    Direction::North, Direction::NorthEast, Direction::East, Direction::SouthEast,
    Direction::South, Direction::SouthWest, Direction::West, Direction::NorthWest,
};

} // namespace

Game::Game(std::unique_ptr<RandomSource> random, Settings settings)
    : Game{std::move(random), ContentSet{settings}}
{
}

Game::Game(std::unique_ptr<RandomSource> random, ContentSet content)
    : Game{std::move(random), std::move(content), nullptr}
{
}

Game::Game(std::unique_ptr<RandomSource> random, ContentSet content, std::unique_ptr<FloorGenerator> generator)
    : random_{std::move(random)}
    , content_{std::move(content)}
    , fixedGenerator_{std::move(generator)}
    , runSeed_{drawRunSeed(*random_)}
    , floor_{1, 1}
    , revealed_{1, 1}
    , revealRadius_{content_.settings.revealRadius}
{
    enterFloor(firstDepth);
    log_.add("You enter the dungeon.");
}

void Game::enterFloor(int depth)
{
    const std::uint64_t seed = floorSeedFor(runSeed_, depth);
    GeneratedFloor generated = fixedGenerator_
        ? fixedGenerator_->generate(seed, depth, settings().floor)
        : generateFloor(seed, depth, settings().floor); // generator chosen per floor
    floor_ = std::move(generated.floor); // the previous floor is discarded: there is no way back up
    revealed_ = RevealMap{floor_.width(), floor_.height()}; // a new floor starts fully hidden
    player_ = generated.start;
    depth_ = depth;
    floorItems_.clear(); // items left on the floor go with it
    shortRestTaken_ = false; // every floor has its own short rest
    revealAroundPlayer();
    placeMerchantOnFloor(seed, generated.start, generated.downStair);
    placeMonstersOnFloor(seed);
}

void Game::placeMonstersOnFloor(std::uint64_t floorSeed)
{
    monsters_.clear(); // monsters belong to their floor
    if (content_.monsters.empty()) {
        return;
    }
    const std::vector<std::size_t> eligible = spawnableMonsters(content_.monsters, depth_, settings().monsterScaling);
    if (eligible.empty()) {
        return;
    }
    SeededRandom placement{floorSeed ^ monsterPlacementStream};
    const std::vector<Position> squares =
        chooseMonsterSquares(floor_, player_, settings().monstersPerFloor, placementSafeDistance, placement);
    for (const Position square : squares) {
        const Region* region = floor_.regionAt(square);
        if (merchant_ && region != nullptr && merchant_->region == region->id) {
            continue; // the merchant's shop is a safe room
        }
        const auto pick = static_cast<std::size_t>(placement.uniformInt(0, static_cast<int>(eligible.size()) - 1));
        spawnMonster(eligible[pick], square, placement);
    }
}

int Game::spawnMonster(std::size_t definition, Position position, RandomSource& wanderRandom)
{
    const MonsterScalingSettings& scaling = settings().monsterScaling;
    const int boosts = scaling.boostsAt(depth_);
    Monster monster;
    monster.id = nextMonsterId_++;
    monster.definition = definition;
    monster.position = position;
    monster.maxHitPoints = content_.monsters[definition].stats.hitPoints + boosts * scaling.hitPointsPerBoost;
    monster.hitPoints = monster.maxHitPoints;
    monster.toHitBonus = boosts * scaling.toHitPerBoost;
    monster.armourClassBonus = boosts * scaling.armourClassPerBoost;
    monster.ticksUntilWander = rollWanderTicks(monster, wanderRandom);
    monsters_.push_back(monster);
    return monster.id;
}

int Game::placeMonster(std::string_view definitionId, Position position)
{
    const auto found = std::find_if(content_.monsters.begin(), content_.monsters.end(),
        [&](const MonsterDefinition& definition) { return definition.id == definitionId; });
    if (found == content_.monsters.end()) {
        throw std::invalid_argument{"unknown monster id: " + std::string{definitionId}};
    }
    if (!floor_.isWalkable(position) || isOccupied(position)) {
        throw std::invalid_argument{"a monster can only be placed on a free walkable square"};
    }
    return spawnMonster(static_cast<std::size_t>(found - content_.monsters.begin()), position, *random_);
}

int Game::rollWanderTicks(const Monster& monster, RandomSource& random) const
{
    const MillisecondRange& range = content_.monsters[monster.definition].wanderIntervalMs;
    return settings().ticksFor(random.uniformInt(range.min, range.max));
}

bool Game::isOccupied(Position position) const
{
    return position == player_ || isMerchantAt(position)
        || std::any_of(monsters_.begin(), monsters_.end(),
               [&](const Monster& monster) { return monster.position == position; });
}

void Game::wanderMonsters()
{
    for (Monster& monster : monsters_) {
        if (--monster.ticksUntilWander <= 0) {
            wander(monster);
            monster.ticksUntilWander = rollWanderTicks(monster, *random_);
        }
    }
}

void Game::wander(Monster& monster)
{
    // One step in a random direction; a blocked direction means it stays put this time.
    const Direction direction = allDirections[static_cast<std::size_t>(
        random_->uniformInt(0, static_cast<int>(allDirections.size()) - 1))];
    const Position target = monster.position + offsetOf(direction);
    if (floor_.isWalkable(target) && !isOccupied(target)) {
        monster.position = target;
    }
}

void Game::submit(const Command& command)
{
    // During character creation only the creation commands do anything, and only then.
    const bool creationCommand = std::holds_alternative<ChooseClassCommand>(command)
        || std::holds_alternative<ChooseRaceCommand>(command)
        || std::holds_alternative<ConfirmCharacterCommand>(command);
    if (creationCommand != (mode_ == GameMode::CharacterCreation)) {
        return;
    }
    // While targeting, only the targeting commands (and pause) do anything.
    const bool targetingCommand = std::holds_alternative<NextTargetCommand>(command)
        || std::holds_alternative<PreviousTargetCommand>(command)
        || std::holds_alternative<ConfirmTargetCommand>(command)
        || std::holds_alternative<CancelTargetingCommand>(command);
    if (targeting_ && !targetingCommand && !std::holds_alternative<PauseCommand>(command)) {
        return;
    }
    std::visit([this](const auto& concrete) { handle(concrete); }, command);
}

void Game::advanceTicks(int ticks)
{
    assert(ticks >= 0);
    // Real time only runs while exploring: paused, aiming and combat all freeze the simulation.
    for (int i = 0; i < ticks && !paused_ && !targeting_ && mode_ == GameMode::Exploration; ++i) {
        advanceOneTick();
    }
}

void Game::advanceOneTick()
{
    ++tick_;
    if (heldMove_ && --ticksUntilNextStep_ <= 0) {
        stepPlayer(*heldMove_, false);
        ticksUntilNextStep_ = settings().ticksFor(settings().moveIntervalMs);
        if (mode_ != GameMode::Exploration) {
            return; // the step attacked a monster: real time stops with the fight
        }
    }
    wanderMonsters();
    checkDetection();
}

void Game::setPlayerCharacter(const PlayerCharacter& character)
{
    character_ = character;
    grantFighterResources(character_); // a hand-built character gets its features' uses too
    updateClassResources(character_, settings().levelling.pastTable.extraSpellSlotEveryLevels); // slots, Channel Divinity
    refreshArmourClass();
    if (character_.trait.revealRadius) {
        setPlayerRevealRadius(*character_.trait.revealRadius);
    }
}

void Game::setPlayerRevealRadius(int radius)
{
    assert(radius > 0);
    revealRadius_ = radius;
}

void Game::revealAroundPlayer()
{
    const Region* region = floor_.regionAt(player_);
    if (region != nullptr && region->kind == RegionKind::Room) {
        // A room's tiles exclude its walls, so reveal every square touching the room as well.
        for (const Position tile : region->tiles) {
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    revealed_.reveal({tile.x + dx, tile.y + dy});
                }
            }
        }
        return;
    }
    const int radius = revealRadius_;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx * dx + dy * dy <= radius * radius) {
                revealed_.reveal({player_.x + dx, player_.y + dy});
            }
        }
    }
}

Snapshot Game::snapshot() const
{
    PlayerStats stats = stats_;
    stats.depth = depth_;
    stats.hp = character_.hitPoints;
    stats.maxHp = character_.maxHitPoints;
    stats.armourClass = character_.armourClass;
    stats.equipment = equipmentView();
    stats.className = character_.className;
    stats.raceName = character_.raceName;
    stats.traitName = character_.trait.name;
    stats.abilities = character_.abilities;
    stats.proficiencyBonus = character_.proficiencyBonus;
    stats.level = character_.level;
    fillLevellingStats(stats); // XP, hit dice, pending improvements (GameLevelling.cpp)
    stats.resources = character_.resources.all();
    stats.shortRestAvailable = !shortRestTaken_;
    fillFighterStats(stats);   // fighting style, Second Wind / Action Surge uses (GameFighter.cpp)
    // Monsters show only on revealed squares (one walking through revealed squares stays visible).
    std::vector<MonsterView> monsters;
    for (const Monster& monster : monsters_) {
        if (!revealed_.isRevealed(monster.position)) {
            continue;
        }
        const MonsterDefinition& definition = content_.monsters[monster.definition];
        monsters.push_back(
            MonsterView{monster.id, definition.name, definition.glyph, monster.position, monster.hitPoints, monster.aware});
    }
    Snapshot snapshot{floor_, revealed_, player_, tick_, stats, paused_, mode_, std::move(monsters), combatView(),
        killer_, creation_, floorItemViews(), inventoryView(),
        merchant_ && revealed_.isRevealed(merchant_->position) ? std::optional{merchant_->position} : std::nullopt,
        shopView()};
    snapshot.seed = random_->seed();
    snapshot.finishedRun = finishedRun();
    snapshot.targeting = targetingView();
    snapshot.spellcasting = spellcastingView();
    return snapshot;
}

std::optional<RunRecord> Game::finishedRun() const
{
    if (mode_ != GameMode::Dead) {
        return std::nullopt;
    }
    // Floors only go down, so the floor the player died on is the deepest one reached.
    return RunRecord{depth_, character_.level, character_.className, character_.raceName, killer_, stats_.gold,
        random_->seed()};
}

void Game::handle(const MoveCommand& command)
{
    if (paused_ || mode_ == GameMode::Dead || mode_ == GameMode::Merchant) {
        return;
    }
    if (mode_ == GameMode::Combat) {
        combatStep(command.direction); // one paid step, no repeat
        return;
    }
    heldMove_ = command.direction;
    ticksUntilNextStep_ = settings().ticksFor(settings().moveIntervalMs);
    stepPlayer(command.direction, true);
    checkDetection();
}

void Game::handle(const StopMovingCommand&)
{
    heldMove_.reset();
}

void Game::handle(const PauseCommand&)
{
    if (mode_ == GameMode::Dead) {
        return;
    }
    paused_ = !paused_;
    heldMove_.reset();
}

void Game::handle(const DescendCommand&)
{
    if (paused_ || mode_ != GameMode::Exploration) {
        return;
    }
    if (floor_.tileAt(player_) != Tile::DownStair) {
        log_.add("There is no way down here.");
        return;
    }
    takeLongRest(); // the way down is a long rest (GameRest.cpp), logged before the arrival
    enterFloor(depth_ + 1);
    log_.add("You descend to depth " + std::to_string(depth_) + ".");
}

void Game::stepPlayer(Direction direction, bool reportBump)
{
    const Position target = player_ + offsetOf(direction);
    if (!floor_.isWalkable(target)) {
        if (reportBump) {
            log_.add("You bump into a wall.");
        }
        return;
    }
    if (Monster* monster = monsterAt(target)) {
        attackFromExploration(*monster); // walking into a monster attacks it, as the attack command does
        return;
    }
    if (isMerchantAt(target)) {
        openShop(); // walking into the merchant starts trading
        return;
    }
    player_ = target;
    revealAroundPlayer();
    pickUpHere(false);
}

} // namespace dungeon

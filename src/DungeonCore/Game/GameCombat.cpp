// Game's combat orchestration: detection into combat, the turn loop, player and monster actions.
// The rules themselves (initiative order, the action economy, attack resolution, approach
// steps) are in Combat/; this file only wires them to the game state and the log.

#include "Game/Game.h"

#include "Combat/MonsterAi.h"
#include "Combat/Attack.h"
#include "Combat/Resistance.h"
#include "Combat/SneakAttack.h"
#include "Combat/Surprise.h"
#include "Core/Abilities.h"
#include "Entities/FighterFeatures.h"
#include "World/LineOfSight.h"

#include <algorithm>
#include <span>
#include <string>
#include <vector>

namespace dungeon {

namespace {

std::string signedModifier(int modifier)
{
    return modifier < 0 ? " - " + std::to_string(-modifier) : " + " + std::to_string(modifier);
}

// The inventory slot holding ammunition item `ammoItem` (ContentSet::items), if any is left.
std::optional<int> ammoSlotFor(const Inventory& inventory, std::size_t ammoItem)
{
    const std::span<const Item> carried = inventory.slots();
    const auto found =
        std::find_if(carried.begin(), carried.end(), [&](const Item& item) { return item.definition == ammoItem; });
    if (found == carried.end()) {
        return std::nullopt;
    }
    return static_cast<int>(found - carried.begin());
}

std::string describeInitiative(const std::string& opening, const InitiativeEntry& entry)
{
    return opening + ": " + std::to_string(entry.roll) + signedModifier(entry.modifier) + " = "
        + std::to_string(entry.total()) + ".";
}

} // namespace

const MonsterDefinition& Game::definitionOf(const Monster& monster) const
{
    return content_.monsters[monster.definition];
}

Monster* Game::monsterAt(Position position)
{
    const auto found = std::find_if(
        monsters_.begin(), monsters_.end(), [&](const Monster& monster) { return monster.position == position; });
    return found == monsters_.end() ? nullptr : &*found;
}

Monster* Game::monsterById(int id)
{
    const auto found =
        std::find_if(monsters_.begin(), monsters_.end(), [&](const Monster& monster) { return monster.id == id; });
    return found == monsters_.end() ? nullptr : &*found;
}

void Game::checkDetection()
{
    if (mode_ == GameMode::Dead) {
        return;
    }
    std::vector<int> spotted;
    for (Monster& monster : monsters_) {
        if (!monster.aware && gridDistance(monster.position, player_) <= detectionRadiusAgainstPlayer(monster)
            && hasLineOfSight(floor_, monster.position, player_)) {
            monster.aware = true;
            spotted.push_back(monster.id);
        }
    }
    if (spotted.empty()) {
        return;
    }
    if (mode_ == GameMode::Exploration) {
        log_.add("Combat!");
    }
    for (const int id : spotted) {
        log_.add("The " + definitionOf(*monsterById(id)).name + " spots you.");
    }
    if (mode_ == GameMode::Exploration) {
        startCombat();
        return;
    }
    for (const int id : spotted) { // already fighting: the newcomers join the order
        encounter_->join(rollInitiativeFor(id));
    }
}

InitiativeEntry Game::rollInitiativeFor(int combatant)
{
    if (combatant == playerCombatant) {
        const InitiativeEntry entry = rollInitiative(combatant, abilityModifier(character_.abilities.dexterity), *random_);
        log_.add(describeInitiative("You roll initiative", entry));
        return entry;
    }
    const MonsterDefinition& definition = definitionOf(*monsterById(combatant));
    const InitiativeEntry entry =
        rollInitiative(combatant, abilityModifier(definition.stats.abilities.dexterity), *random_);
    log_.add(describeInitiative("The " + definition.name + " rolls initiative", entry));
    return entry;
}

TurnBudget Game::turnBudgetFor(int combatant) const
{
    if (combatant == playerCombatant) {
        return TurnBudget::forSpeed(playerSpeed(character_, content_.properties));
    }
    const auto found = std::find_if(
        monsters_.begin(), monsters_.end(), [&](const Monster& monster) { return monster.id == combatant; });
    return TurnBudget::forSpeed(definitionOf(*found).stats.speed);
}

void Game::startCombat()
{
    mode_ = GameMode::Combat;
    heldMove_.reset(); // discard buffered input: a held key doesn't carry into combat
    attackedThisTurn_ = false;
    sneakAttackUsedThisTurn_ = false;

    // The player, then every aware monster in id order, rolls initiative.
    std::vector<InitiativeEntry> entries{rollInitiativeFor(playerCombatant)};
    for (const Monster& monster : monsters_) {
        if (monster.aware) {
            entries.push_back(rollInitiativeFor(monster.id));
        }
    }
    encounter_.emplace(std::move(entries), TurnBudget{});
    encounter_->budget() = turnBudgetFor(encounter_->active());
    runMonsterTurns();
}

void Game::endCombat()
{
    encounter_.reset();
    hiddenSinceRound_.reset();
    mode_ = GameMode::Exploration;
    ticksUntilNextStep_ = 0;
    log_.add("The fight is over.");
}

bool Game::isPlayersTurn() const
{
    return mode_ == GameMode::Combat && encounter_ && encounter_->active() == playerCombatant;
}

void Game::endTurn()
{
    attackedThisTurn_ = false;
    sneakAttackUsedThisTurn_ = false;
    endHiddenAtEndOfTurn();
    encounter_->endTurn(turnBudgetFor(encounter_->nextCombatant()));
    runMonsterTurns();
}

void Game::runMonsterTurns()
{
    while (mode_ == GameMode::Combat && encounter_->active() != playerCombatant) {
        Monster& monster = *monsterById(encounter_->active());
        bool escaped = false;
        if (monster.surprised) {
            monster.surprised = false;
            log_.add("The " + definitionOf(monster).name + " is surprised and loses its turn.");
        }
        else {
            escaped = takeMonsterTurn(monster);
        }
        if (mode_ != GameMode::Combat) {
            return; // the player died
        }
        encounter_->endTurn(turnBudgetFor(encounter_->nextCombatant()));
        if (escaped) {
            // Out of sight, it gives up the fight (it may spot you again later).
            monster.aware = false;
            encounter_->leave(monster.id);
            log_.add("The " + definitionOf(monster).name + " escapes.");
            if (endCombatIfNoHostiles()) {
                return;
            }
        }
    }
    if (mode_ == GameMode::Combat && encounter_->round() > 1) {
        log_.add("Round " + std::to_string(encounter_->round()) + ": your turn.");
    }
}

bool Game::takeMonsterTurn(Monster& monster)
{
    const MonsterDefinition& definition = definitionOf(monster);
    TurnBudget& budget = encounter_->budget();
    std::vector<Position> allies;
    for (const Monster& other : monsters_) {
        if (other.aware && other.id != monster.id) {
            allies.push_back(other.position);
        }
    }
    MonsterTurnSituation situation{floor_, definition, monster.position, player_, monster.hitPoints,
        monster.maxHitPoints, budget.movementLeft(), std::move(allies),
        [this](Position square) { return isOccupied(square); }, settings().monsterAi};
    situation.turned = monster.turnedRounds > 0;
    const MonsterTurnPlan plan = planMonsterTurn(situation);
    if (monster.turnedRounds > 0 && --monster.turnedRounds == 0) {
        log_.add("The " + definition.name + " is no longer turned.");
    }

    if (plan.fleeing) {
        log_.add("The " + definition.name + " flees!");
    }
    for (const Position step : plan.steps) {
        if (!budget.spendMovement()) {
            break;
        }
        monster.position = step;
    }
    if (plan.attack && budget.spendAction()) {
        monsterAttack(monster, *plan.attack);
    }
    const bool outOfSight = gridDistance(monster.position, player_) > definition.detectionRadius
        || !hasLineOfSight(floor_, monster.position, player_);
    return plan.fleeing && mode_ == GameMode::Combat && outOfSight;
}

int Game::armourClassOf(const Monster& monster) const
{
    return definitionOf(monster).stats.armourClass + monster.armourClassBonus;
}

void Game::monsterAttack(const Monster& attacker, MonsterAttackKind kind)
{
    const MonsterDefinition& definition = definitionOf(attacker);
    const std::string monsterName = "The " + definition.name;
    std::string opening = monsterName + " attacks you";
    const MonsterAttack* attack = &definition.attack;
    if (kind == MonsterAttackKind::Ranged) {
        attack = &*definition.rangedAttack;
        opening = monsterName + " attacks you with " + attack->name;
    }
    else if (kind == MonsterAttackKind::Spell) {
        attack = &*definition.spell;
        opening = monsterName + " casts " + attack->name + " at you";
    }
    AttackProfile profile = attackProfile(*attack);
    profile.attackBonus += attacker.toHitBonus;
    const AttackResult result = resolveAttack(profile, character_.armourClass, *random_);
    log_.add(describeAttack(opening, result));
    if (!result.hit) {
        return;
    }
    damagePlayer(result.damage, attack->damageType, definition.name, "the " + definition.name);
}

void Game::damagePlayer(int damage, std::optional<DamageType> type, const std::string& killer, const std::string& killedBy)
{
    const std::vector<DamageType> resistances = playerResistances(character_, content_.properties);
    const ResistedDamage taken = applyResistances(damage, type, resistances);
    if (taken.resisted) {
        const std::vector<DamageType>& racial = character_.trait.resistances;
        const bool fromTrait = std::find(racial.begin(), racial.end(), *type) != racial.end();
        log_.add((fromTrait ? character_.trait.name + ": you" : std::string{"You"}) + " resist the "
            + std::string{toString(*type)} + " damage (" + std::to_string(damage) + " halved to "
            + std::to_string(taken.damage) + ").");
    }
    character_.hitPoints = std::max(0, character_.hitPoints - taken.damage);
    if (character_.hitPoints == 0) {
        mode_ = GameMode::Dead;
        killer_ = killer;
        encounter_.reset();
        heldMove_.reset();
        targeting_.reset();
        log_.add("You die. Killed by " + killedBy + " on depth " + std::to_string(depth_) + ".");
    }
}

void Game::playerAttack(Monster& target, Hand hand)
{
    const PlayerWeaponAttack attack = playerWeaponAttack(character_, content_.items, hand, content_.properties);
    if (attack.ammoItem && !ammoSlotFor(inventory_, *attack.ammoItem)) {
        log_.add("You have no " + attack.ammoName + " left for your " + attack.weaponName + ".");
        return;
    }
    TurnBudget& budget = encounter_->budget();
    if (hand == Hand::Main ? !budget.spendAction() : !budget.spendBonusAction()) {
        log_.add(hand == Hand::Main ? "You have already used your action this turn."
                                    : "You have already used your bonus action this turn.");
        return;
    }
    if (hand == Hand::Main) {
        attackedThisTurn_ = true;
    }
    lastTargetId_ = target.id; // targeting preselects it next time (GameTargeting.cpp)
    // Extra Attack: the Attack action may make several attacks. Once the target is dead, the rest
    // go to the nearest monster in reach that is in the fight, if there is one.
    const int attacks = hand == Hand::Main ? attacksPerAttackAction(character_) : 1;
    int targetId = target.id;
    for (int i = 0; i < attacks && mode_ == GameMode::Combat; ++i) {
        Monster* current = monsterById(targetId);
        if (current == nullptr) {
            current = nearestInReach(hand, true);
            if (current == nullptr) {
                break;
            }
            targetId = current->id;
        }
        if (attack.ammoItem) {
            const std::optional<int> ammoSlot = ammoSlotFor(inventory_, *attack.ammoItem);
            if (!ammoSlot) {
                log_.add("You have no " + attack.ammoName + " left for your " + attack.weaponName + ".");
                break;
            }
            inventory_.take(*ammoSlot, 1);
        }
        strike(*current, attack, hand);
    }
}

void Game::strike(Monster& target, const PlayerWeaponAttack& attack, Hand hand)
{
    const MonsterDefinition& definition = definitionOf(target);
    // attack.profile carries Lucky (rerollNaturalOnes) on every hand and weapon (Combat/PlayerGear.h).
    AttackProfile profile = attack.profile;
    profile.advantage = hasAdvantageAgainst(target);
    if (hiddenSinceRound_) {
        hiddenSinceRound_.reset(); // attacking gives you away
        log_.add("You strike from hiding.");
    }
    const AttackResult result = resolveAttack(profile, armourClassOf(target), *random_);
    if (result.rerolledNaturalOne) {
        log_.add(character_.trait.name + ": you reroll a natural 1.");
    }
    std::string opening = "You attack the " + definition.name;
    if (attack.ranged) {
        opening = "You shoot the " + definition.name + " with your " + attack.weaponName;
    }
    else if (hand == Hand::Off) {
        opening = "You attack the " + definition.name + " with your off-hand " + attack.weaponName;
    }
    log_.add(describeAttack(opening, result));
    if (!result.rerolledDamageDice.empty()) {
        std::string rerolled;
        for (const int die : result.rerolledDamageDice) {
            rerolled += (rerolled.empty() ? "a " : " and a ") + std::to_string(die);
        }
        log_.add("Great Weapon Fighting: you reroll " + rerolled + ".");
    }
    int damage = result.damage;
    if (character_.hasFeature("sneak_attack") && !sneakAttackUsedThisTurn_ && qualifiesForSneakAttack(attack, result)) {
        sneakAttackUsedThisTurn_ = true;
        const DiceExpression dice = sneakAttackDice(character_.level);
        const DiceRoll sneak = roll(dice, *random_, result.critical);
        DiceExpression rolled = dice;
        rolled.count = static_cast<int>(sneak.dice.size());
        log_.add("Sneak Attack: +" + std::to_string(sneak.total) + " damage (" + toString(rolled) + ": "
            + describe(sneak) + ").");
        damage += sneak.total;
    }
    // Magic weapon properties on every hit: extra damage dice (doubled on a critical), then
    // Vampiric on the total damage dealt.
    if (result.hit) {
        for (const PlayerWeaponAttack::OnHit& extra : attack.onHitDamage) {
            const DiceRoll extraRoll = roll(extra.damage.dice, *random_, result.critical);
            const int extraDamage = std::max(0, extraRoll.total);
            damage += extraDamage;
            log_.add(extra.property + ": +" + std::to_string(extraDamage) + " "
                + std::string{toString(extra.damage.type)} + " damage (" + toString(extra.damage.dice)
                + (result.critical ? " doubled" : "") + ": " + describe(extraRoll) + ").");
        }
        if (attack.lifeStealPercent > 0) {
            const int dealt = std::min(damage, target.hitPoints);
            const int healed = std::min(dealt * attack.lifeStealPercent / 100, character_.maxHitPoints - character_.hitPoints);
            if (healed > 0) {
                character_.hitPoints += healed;
                log_.add("Your weapon drinks the " + definition.name + "'s life: you regain " + std::to_string(healed)
                    + " hit points.");
            }
        }
    }
    if (!target.aware) {
        // Attacking a monster wakes it; it joins the fight, maybe surprised.
        checkSurprise(target);
        if (damage < target.hitPoints) {
            encounter_->join(rollInitiativeFor(target.id));
        }
    }
    else {
        checkSurprise(target); // already in the fight: only a trait (Keen Senses) can surprise it
    }
    if (!result.hit) {
        return;
    }
    target.hitPoints -= damage;
    if (target.hitPoints > 0) {
        breakTurning(target, damage);
        return;
    }
    killMonster(target);
}

void Game::killMonster(Monster& target)
{
    const MonsterDefinition& definition = definitionOf(target);
    log_.add("The " + definition.name + " dies.");
    gainExperience(content_.levelling.experienceFor(definition.challengeRating));
    dropLoot(target);
    encounter_->leave(target.id);
    const int deadId = target.id;
    std::erase_if(monsters_, [&](const Monster& monster) { return monster.id == deadId; });
    endCombatIfNoHostiles();
}

bool Game::hasAdvantageAgainst(const Monster& target) const
{
    // 5e: attacking a creature that can't see you coming (it hasn't noticed you, or is surprised).
    return !target.aware || target.surprised || hiddenSinceRound_.has_value();
}

bool Game::endCombatIfNoHostiles()
{
    const bool hostileLeft =
        std::any_of(monsters_.begin(), monsters_.end(), [](const Monster& monster) { return monster.aware; });
    if (hostileLeft) {
        return false;
    }
    endCombat();
    return true;
}

void Game::attackFromExploration(Monster& target)
{
    const int targetId = target.id;
    log_.add("Combat!");
    checkSurprise(target);
    startCombat();
    // Monsters ahead of the player in initiative have had their turns; now the player attacks.
    if (Monster* stillThere = monsterById(targetId); stillThere != nullptr && isPlayersTurn()) {
        playerAttack(*stillThere);
    }
}

void Game::checkSurprise(Monster& target)
{
    const bool surprised =
        isSurprised(SurpriseCheck{character_, definitionOf(target), target.aware, hasActedThisFight(target.id)});
    target.aware = true;
    if (surprised && !target.surprised) {
        target.surprised = true;
        log_.add("You catch the " + definitionOf(target).name + " by surprise!");
    }
}

bool Game::hasActedThisFight(int monsterId) const
{
    if (!encounter_ || !encounter_->contains(monsterId)) {
        return false;
    }
    if (encounter_->round() > 1) {
        return true;
    }
    // Round 1: it has acted if it comes before the active combatant in the order.
    for (const InitiativeEntry& entry : encounter_->order()) {
        if (entry.combatant == encounter_->active()) {
            return false;
        }
        if (entry.combatant == monsterId) {
            return true;
        }
    }
    return false;
}

void Game::combatStep(Direction direction)
{
    if (!isPlayersTurn()) {
        return;
    }
    const Position target = player_ + offsetOf(direction);
    if (Monster* monster = monsterAt(target)) {
        playerAttack(*monster); // moving into a monster attacks it
        return;
    }
    if (!floor_.isWalkable(target)) {
        log_.add("You bump into a wall.");
        return;
    }
    if (isMerchantAt(target)) {
        log_.add("The merchant won't trade in the middle of a fight.");
        return;
    }
    if (!encounter_->budget().spendMovement()) {
        log_.add("You have no movement left this turn.");
        return;
    }
    player_ = target;
    revealAroundPlayer();
    pickUpHere(false); // picking things up is free
    checkDetection();
}

void Game::handle(const AttackCommand& command)
{
    const bool exploring = mode_ == GameMode::Exploration;
    if (paused_ || !(exploring || isPlayersTurn())) {
        return;
    }
    Monster* target = attackTarget(command.target, Hand::Main);
    if (target == nullptr) {
        return;
    }
    if (exploring) {
        attackFromExploration(*target);
        return;
    }
    playerAttack(*target);
}

bool Game::inReach(const Monster& monster, Hand hand) const
{
    const int reach = playerWeaponAttack(character_, content_.items, hand, content_.properties).reach;
    const int distance = gridDistance(monster.position, player_);
    return distance <= reach && (distance <= 1 || hasLineOfSight(floor_, player_, monster.position));
}

Monster* Game::nearestInReach(Hand hand, bool inFightOnly)
{
    Monster* nearest = nullptr;
    for (Monster& monster : monsters_) { // monsters_ is in id order, so ties go to the lowest id
        if ((!inFightOnly || monster.aware) && inReach(monster, hand)
            && (nearest == nullptr
                || gridDistance(monster.position, player_) < gridDistance(nearest->position, player_))) {
            nearest = &monster;
        }
    }
    return nearest;
}

Monster* Game::attackTarget(std::optional<int> id, Hand hand)
{
    if (id) {
        Monster* target = monsterById(*id);
        if (target == nullptr || !inReach(*target, hand)) {
            log_.add("That target is out of reach.");
            return nullptr;
        }
        return target;
    }
    Monster* nearest = nearestInReach(hand, false);
    if (nearest == nullptr) {
        log_.add("There is nothing in reach to attack.");
    }
    return nearest;
}

void Game::handle(const OffHandAttackCommand& command)
{
    if (paused_ || !isPlayersTurn()) {
        return;
    }
    if (const std::string problem = offHandAttackProblem(character_, content_.items); !problem.empty()) {
        log_.add(problem);
        return;
    }
    if (!attackedThisTurn_) {
        log_.add("Attack with your main hand first; then your off hand can follow up.");
        return;
    }
    if (Monster* target = attackTarget(command.target, Hand::Off)) {
        playerAttack(*target, Hand::Off);
    }
}

void Game::handle(const EndTurnCommand&)
{
    if (paused_ || !isPlayersTurn()) {
        return;
    }
    endTurn();
}

std::optional<CombatView> Game::combatView() const
{
    if (mode_ != GameMode::Combat || !encounter_) {
        return std::nullopt;
    }
    CombatView view;
    for (const InitiativeEntry& entry : encounter_->order()) {
        std::string name = "You";
        if (entry.combatant != playerCombatant) {
            const auto found = std::find_if(monsters_.begin(), monsters_.end(),
                [&](const Monster& monster) { return monster.id == entry.combatant; });
            name = definitionOf(*found).name;
        }
        view.order.push_back(InitiativeView{entry.combatant, std::move(name), entry.total()});
    }
    view.activeId = encounter_->active();
    view.round = encounter_->round();
    view.movementLeft = encounter_->budget().movementLeft();
    view.actionAvailable = encounter_->budget().hasAction();
    view.bonusActionAvailable = encounter_->budget().hasBonusAction();
    view.hidden = hiddenSinceRound_.has_value();
    return view;
}

} // namespace dungeon

// Game's spellcasting orchestration: the cast-spell and Turn Undead commands, paying for them,
// and resolving them on monsters and (for area spells) on the player. The rules (slots, the
// spell list, DC and attack bonus, cantrip scaling) are in Magic/Spellcasting.h; saving throws in
// Combat/SavingThrow.h; who an area covers in Combat/Targeting.h.

#include "Game/Game.h"

#include "Combat/Attack.h"
#include "Entities/Levelling.h"
#include "Magic/Spellcasting.h"
#include "World/LineOfSight.h"

#include <algorithm>
#include <string>
#include <vector>

namespace dungeon {

namespace {

constexpr int turnUndeadRangeSquares = 6; // 30 ft
constexpr int turnedForRounds = 10;       // 5e: one minute

std::string damageText(int amount, std::optional<DamageType> type)
{
    return std::to_string(amount) + (type ? " " + std::string{toString(*type)} : std::string{}) + " damage";
}

std::string rollText(const DiceExpression& dice, const DiceRoll& rolled)
{
    return "(" + toString(dice) + ": " + describe(rolled) + ")";
}

// The damage a creature takes from a saving-throw spell, given its save.
int damageAfterSave(int rolled, bool saved, bool halfOnSave)
{
    if (!saved) {
        return rolled;
    }
    return halfOnSave ? rolled / 2 : 0;
}

} // namespace

std::optional<std::string> Game::castingRefusal(std::size_t spell) const
{
    const SpellDefinition& definition = content_.spells[spell];
    const std::vector<std::size_t> castable = castableSpells(character_, content_.spells);
    if (std::find(castable.begin(), castable.end(), spell) == castable.end()) {
        return "You can't cast " + definition.name + ".";
    }
    if (definition.level > 0 && !slotToSpend(character_, definition.level)) {
        return "You have no spell slots left for " + definition.name + ".";
    }
    if (mode_ == GameMode::Combat) {
        if (definition.castingTime == CastingTime::BonusAction && !encounter_->budget().hasBonusAction()) {
            return "You have already used your bonus action this turn.";
        }
        if (definition.castingTime == CastingTime::Action && !encounter_->budget().hasAction()) {
            return "You have already used your action this turn.";
        }
    }
    return std::nullopt;
}

void Game::handle(const CastSpellCommand& command)
{
    const bool exploring = mode_ == GameMode::Exploration;
    if (paused_ || !(exploring || isPlayersTurn())) {
        return;
    }
    const auto found = std::find_if(content_.spells.begin(), content_.spells.end(),
        [&](const SpellDefinition& spell) { return spell.id == command.spellId; });
    if (found == content_.spells.end()) {
        log_.add("You know no spell called " + command.spellId + ".");
        return;
    }
    const auto spell = static_cast<std::size_t>(found - content_.spells.begin());
    if (const std::optional<std::string> refusal = castingRefusal(spell)) {
        log_.add(*refusal);
        return;
    }
    heldMove_.reset();
    if (found->target == SpellTarget::Self) {
        castSpell(spell, nullptr);
        return;
    }
    requestTarget(TargetingRequest{found->name, found->range, found->areaRadius}, CastSpellAction{spell},
        "There is nothing in range of " + found->name + ".");
}

void Game::resolveTargetAction(const CastSpellAction& action, Monster& target)
{
    if (mode_ != GameMode::Exploration) {
        castSpell(action.spell, &target);
        return;
    }
    // Exploring: the spell starts the fight, as an attack does (Game::attackFromExploration).
    const int targetId = target.id;
    log_.add("Combat!");
    checkSurprise(target);
    startCombat();
    if (Monster* stillThere = monsterById(targetId); stillThere != nullptr && isPlayersTurn()) {
        castSpell(action.spell, stillThere);
    }
}

void Game::castSpell(std::size_t spell, Monster* target)
{
    const SpellDefinition& definition = content_.spells[spell];
    if (const std::optional<std::string> refusal = castingRefusal(spell)) {
        log_.add(*refusal);
        return;
    }
    // Pay: the action (or bonus action) in combat, and a slot for a levelled spell.
    if (mode_ == GameMode::Combat) {
        TurnBudget& budget = encounter_->budget();
        definition.castingTime == CastingTime::BonusAction ? budget.spendBonusAction() : budget.spendAction();
    }
    std::optional<int> slot;
    if (definition.level > 0) {
        slot = slotToSpend(character_, definition.level);
        character_.resources.spend(spellSlotId(*slot));
    }
    log_.add("You cast " + definition.name + (target ? " at the " + definitionOf(*target).name : std::string{})
        + (slot ? " with a " + ordinal(*slot) + "-level slot" : std::string{}) + ".");

    const DiceExpression dice = spellDice(definition, character_);
    if (definition.healing) {
        const DiceRoll rolled = roll(dice, *random_);
        const int healed = std::min(std::max(0, rolled.total), character_.maxHitPoints - character_.hitPoints);
        character_.hitPoints += healed;
        log_.add("You regain " + std::to_string(healed) + " HP " + rollText(dice, rolled) + ".");
        return;
    }
    if (target == nullptr) {
        return; // loading rejects damage spells without a creature target
    }
    lastTargetId_ = target->id;
    const bool advantage = hasAdvantageAgainst(*target);
    hiddenSinceRound_.reset(); // casting at a creature gives you away
    const std::string targetName = definitionOf(*target).name;

    if (definition.resolution == SpellResolution::SavingThrow) {
        // One damage roll; every creature in the area (or the target alone) saves against it.
        const DiceRoll rolled = roll(dice, *random_);
        log_.add(definition.name + ": " + damageText(rolled.total, definition.damageType) + " " + rollText(dice, rolled)
            + ".");
        const int difficultyClass = spellSaveDc(character_);
        const char* ability = abilityShortName(definition.saveAbility);
        std::vector<int> caught; // monster ids, in area order (the target alone without an area)
        bool playerCaught = false;
        if (definition.areaRadius == 0) {
            caught.push_back(target->id);
        }
        else {
            for (const Position square : areaOfEffect(floor_, target->position, definition.areaRadius)) {
                if (square == player_) {
                    caught.push_back(playerCombatant);
                    playerCaught = true;
                }
                if (const Monster* there = monsterAt(square)) {
                    caught.push_back(there->id);
                }
            }
        }
        int playerDamage = 0;
        std::vector<int> dead;
        for (const int id : caught) {
            if (id == playerCombatant) {
                const SavingThrowResult save = playerSavingThrow(definition.saveAbility, difficultyClass);
                log_.add(describeSavingThrow("You make a " + std::string{ability} + " save", save));
                playerDamage = damageAfterSave(rolled.total, save.success, definition.halfOnSave);
                continue;
            }
            Monster& monster = *monsterById(id);
            const MonsterDefinition& caughtDefinition = definitionOf(monster);
            const SavingThrowResult save = rollSavingThrow(
                abilityModifier(caughtDefinition.stats.abilities, definition.saveAbility), difficultyClass, *random_);
            log_.add(describeSavingThrow("The " + caughtDefinition.name + " makes a " + ability + " save", save));
            const int damage = damageAfterSave(rolled.total, save.success, definition.halfOnSave);
            if (damage > 0) {
                log_.add("The " + caughtDefinition.name + " takes " + damageText(damage, definition.damageType) + ".");
            }
            if (damageMonsterWithSpell(monster, damage)) {
                dead.push_back(id);
            }
        }
        // Deaths and your own damage once every save is rolled (a death may end the fight).
        for (const int id : dead) {
            if (Monster* monster = monsterById(id)) {
                killMonster(*monster);
            }
        }
        if (playerCaught && playerDamage > 0) {
            log_.add("You take " + damageText(playerDamage, definition.damageType) + ".");
            damagePlayer(playerDamage, definition.damageType, "your own " + definition.name,
                "your own " + definition.name);
        }
        return;
    }

    int damage = 0;
    if (definition.resolution == SpellResolution::AttackRoll) {
        AttackProfile profile;
        profile.attackBonus = spellAttackBonus(character_);
        profile.damage = dice;
        profile.advantage = advantage;
        profile.rerollNaturalOnes = character_.trait.rerollNaturalOnes;
        const AttackResult result = resolveAttack(profile, armourClassOf(*target), *random_);
        if (result.rerolledNaturalOne) {
            log_.add(character_.trait.name + ": you reroll a natural 1.");
        }
        log_.add(describeAttack(definition.name + " at the " + targetName, result));
        damage = result.hit ? result.damage : 0;
    }
    else { // Automatic: every dart hits
        for (int dart = 0; dart < definition.darts; ++dart) {
            const DiceRoll rolled = roll(dice, *random_);
            damage += rolled.total;
            log_.add(definition.name + (definition.darts > 1 ? ": a dart hits the " : " hits the ") + targetName
                + " for " + std::to_string(rolled.total) + " " + rollText(dice, rolled) + ".");
        }
    }
    if (damageMonsterWithSpell(*target, damage)) {
        killMonster(*target);
    }
}

bool Game::damageMonsterWithSpell(Monster& target, int damage)
{
    if (!target.aware) {
        // A spell wakes what it hits; it joins the fight, maybe surprised.
        checkSurprise(target);
        if (damage < target.hitPoints && encounter_) {
            encounter_->join(rollInitiativeFor(target.id));
        }
    }
    else {
        checkSurprise(target); // already in the fight: only a trait (Keen Senses) can surprise it
    }
    if (damage <= 0) {
        return false;
    }
    target.hitPoints -= damage;
    if (target.hitPoints > 0) {
        breakTurning(target, damage);
        return false;
    }
    return true;
}

void Game::breakTurning(Monster& target, int damage)
{
    if (damage > 0 && target.turnedRounds > 0) {
        target.turnedRounds = 0;
        log_.add("The " + definitionOf(target).name + " is no longer turned.");
    }
}

SavingThrowResult Game::playerSavingThrow(Ability ability, int difficultyClass)
{
    const std::vector<Ability>& proficient = character_.savingThrowProficiencies;
    const bool proficiency = std::find(proficient.begin(), proficient.end(), ability) != proficient.end();
    const int modifier = abilityModifier(character_.abilities, ability) + (proficiency ? character_.proficiencyBonus : 0);
    const SavingThrowResult save =
        rollSavingThrow(modifier, difficultyClass, *random_, RollEdge{}, character_.trait.rerollNaturalOnes);
    if (save.rerolledNaturalOne) {
        log_.add(character_.trait.name + ": you reroll a natural 1.");
    }
    return save;
}

std::vector<int> Game::undeadInTurningRange() const
{
    std::vector<int> undead;
    for (const Monster& monster : monsters_) {
        if (definitionOf(monster).isUndead() && gridDistance(monster.position, player_) <= turnUndeadRangeSquares
            && hasLineOfSight(floor_, player_, monster.position)) {
            undead.push_back(monster.id);
        }
    }
    return undead;
}

void Game::handle(const TurnUndeadCommand&)
{
    const bool exploring = mode_ == GameMode::Exploration;
    if (paused_ || !(exploring || isPlayersTurn())) {
        return;
    }
    if (!character_.hasFeature(channelDivinityId)) {
        log_.add("You can't channel divinity.");
        return;
    }
    if (character_.resources.usesLeft(channelDivinityId) == 0) {
        log_.add("You have no Channel Divinity left.");
        return;
    }
    if (!exploring && !encounter_->budget().hasAction()) {
        log_.add("You have already used your action this turn.");
        return;
    }
    const std::vector<int> undead = undeadInTurningRange();
    if (undead.empty()) {
        log_.add("There are no undead within 30 feet.");
        return;
    }
    heldMove_.reset();
    if (exploring) {
        log_.add("Combat!");
        for (const int id : undead) {
            monsterById(id)->aware = true; // they feel your holy symbol: the fight starts
        }
        startCombat();
        if (!isPlayersTurn()) {
            return;
        }
    }
    turnUndead();
}

void Game::turnUndead()
{
    encounter_->budget().spendAction();
    character_.resources.spend(channelDivinityId);
    const int difficultyClass = spellSaveDc(character_);
    log_.add("You present your holy symbol: Turn Undead (DC " + std::to_string(difficultyClass) + ").");
    for (const int id : undeadInTurningRange()) {
        Monster& monster = *monsterById(id);
        const MonsterDefinition& definition = definitionOf(monster);
        const SavingThrowResult save = rollSavingThrow(
            abilityModifier(definition.stats.abilities, Ability::Wisdom), difficultyClass, *random_);
        log_.add(describeSavingThrow("The " + definition.name + " makes a WIS save", save));
        if (save.success) {
            log_.add("The " + definition.name + " resists.");
            continue;
        }
        monster.turnedRounds = turnedForRounds;
        log_.add("The " + definition.name + " is turned!");
    }
}

std::optional<SpellcastingView> Game::spellcastingView() const
{
    if (!character_.spellcasting) {
        return std::nullopt;
    }
    SpellcastingView view;
    view.ability = abilityShortName(character_.spellcasting->ability);
    view.saveDc = spellSaveDc(character_);
    view.attackBonus = spellAttackBonus(character_);
    view.turnUndead = character_.hasFeature(channelDivinityId);
    view.spellbook = keepsSpellbook(character_);
    for (const std::size_t index : castableSpells(character_, content_.spells)) {
        const SpellDefinition& spell = content_.spells[index];
        SpellView entry;
        entry.id = spell.id;
        entry.name = spell.name;
        entry.level = spell.level;
        entry.bonusAction = spell.castingTime == CastingTime::BonusAction;
        entry.area = spell.areaRadius > 0;
        entry.self = spell.target == SpellTarget::Self;
        entry.rangeSquares = spell.range;
        entry.slotAvailable = spell.level == 0 || slotToSpend(character_, spell.level).has_value();
        entry.description = spell.description;
        view.spells.push_back(std::move(entry));
    }
    return view;
}

} // namespace dungeon

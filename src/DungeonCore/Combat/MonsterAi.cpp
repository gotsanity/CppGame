#include "Combat/MonsterAi.h"

#include "Combat/Approach.h"
#include "World/LineOfSight.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <tuple>
#include <utility>

namespace dungeon {

namespace {

constexpr Position neighbourOffsets[] = {
    {0, -1}, {1, 0}, {0, 1}, {-1, 0}, // orthogonal first, so ties prefer straight steps
    {1, -1}, {1, 1}, {-1, 1}, {-1, -1},
};

int squaredDistance(Position a, Position b)
{
    const int dx = a.x - b.x;
    const int dy = a.y - b.y;
    return dx * dx + dy * dy;
}

// Plans one turn step by step, tracking where the monster would be.
class TurnPlanner {
public:
    explicit TurnPlanner(const MonsterTurnSituation& situation)
        : s_{situation}
        , position_{situation.self}
        , movementLeft_{situation.movement}
    {
    }

    MonsterTurnPlan plan()
    {
        if (s_.turned) {
            flee();
            plan_.attack.reset(); // turned: it can't take actions against you, cornered or not
        }
        else if (shouldFlee(s_.definition, s_.hitPoints, s_.maxHitPoints, s_.tuning)) {
            flee();
        }
        else {
            switch (s_.definition.archetype) {
            case MonsterArchetype::Brute:
                charge();
                break;
            case MonsterArchetype::Skirmisher:
                keepAtRange(*s_.definition.rangedAttack, MonsterAttackKind::Ranged, false);
                break;
            case MonsterArchetype::Caster:
                keepAtRange(*s_.definition.spell, MonsterAttackKind::Spell, true);
                break;
            }
        }
        return std::move(plan_);
    }

private:
    int distance() const { return gridDistance(position_, s_.player); }

    bool blocked(Position square) const { return square != s_.self && s_.isOccupied(square); }

    bool canHitFrom(Position from, const MonsterAttack& attack) const
    {
        return gridDistance(from, s_.player) <= attack.range && hasLineOfSight(s_.floor, from, s_.player);
    }

    void moveTo(Position square)
    {
        position_ = square;
        plan_.steps.push_back(square);
        --movementLeft_;
    }

    bool stepCloser()
    {
        const auto step = stepToward(s_.floor, position_, s_.player, [&](Position square) { return blocked(square); });
        if (!step) {
            return false;
        }
        moveTo(*step);
        return true;
    }

    // A step that takes it strictly farther from the player (by grid distance, then straight-line
    // distance), preferring squares where `keep` holds. With `keepRequired`, only such squares.
    bool stepAway(const std::function<bool(Position)>& keep, bool keepRequired)
    {
        const auto here = std::make_tuple(distance(), squaredDistance(position_, s_.player));
        std::optional<Position> best;
        std::tuple<bool, int, int> bestKey{};
        for (const Position offset : neighbourOffsets) {
            const Position next = position_ + offset;
            if (!s_.floor.isWalkable(next) || blocked(next)) {
                continue;
            }
            const auto there = std::make_tuple(gridDistance(next, s_.player), squaredDistance(next, s_.player));
            if (there <= here) {
                continue;
            }
            const bool keeps = keep(next);
            if (keepRequired && !keeps) {
                continue;
            }
            const auto key = std::make_tuple(keeps, std::get<0>(there), std::get<1>(there));
            if (!best || key > bestKey) {
                best = next;
                bestKey = key;
            }
        }
        if (!best) {
            return false;
        }
        moveTo(*best);
        return true;
    }

    void meleeIfAdjacent()
    {
        if (distance() <= 1) {
            plan_.attack = MonsterAttackKind::Melee;
        }
    }

    void charge()
    {
        while (movementLeft_ > 0 && distance() > 1 && stepCloser()) {
        }
        if (distance() <= 1) {
            plan_.attack = MonsterAttackKind::Melee;
        }
        else if (s_.definition.rangedAttack && canHitFrom(position_, *s_.definition.rangedAttack)) {
            plan_.attack = MonsterAttackKind::Ranged;
        }
        else if (s_.definition.spell && canHitFrom(position_, *s_.definition.spell)) {
            plan_.attack = MonsterAttackKind::Spell;
        }
    }

    void keepAtRange(const MonsterAttack& attack, MonsterAttackKind kind, bool stayBehindAllies)
    {
        int wanted = s_.tuning.keepDistance;
        if (stayBehindAllies && !s_.allies.empty()) {
            int nearestAlly = gridDistance(s_.allies.front(), s_.player);
            for (const Position ally : s_.allies) {
                nearestAlly = std::min(nearestAlly, gridDistance(ally, s_.player));
            }
            wanted = std::max(wanted, nearestAlly + 1);
        }
        wanted = std::min(wanted, attack.range);

        const auto inReach = [&](Position square) { return canHitFrom(square, attack); };
        // Back off, keeping the player in reach if it has them in reach now.
        const bool hadReach = inReach(position_);
        while (movementLeft_ > 0 && distance() < wanted && stepAway(inReach, hadReach)) {
        }
        // Close in only as far as it takes to get the player in range and sight.
        while (movementLeft_ > 0 && !inReach(position_) && stepCloser()) {
        }
        if (distance() <= 1) {
            plan_.attack = MonsterAttackKind::Melee;
        }
        else if (inReach(position_)) {
            plan_.attack = kind;
        }
    }

    void flee()
    {
        plan_.fleeing = true;
        const auto anywhere = [](Position) { return true; };
        while (movementLeft_ > 0 && stepAway(anywhere, false)) {
        }
        meleeIfAdjacent(); // cornered: it fights
    }

    const MonsterTurnSituation& s_;
    Position position_;
    int movementLeft_;
    MonsterTurnPlan plan_;
};

} // namespace

bool shouldFlee(const MonsterDefinition& definition, int hitPoints, int maxHitPoints, const MonsterAiSettings& tuning)
{
    return definition.cowardly && hitPoints * 100 < maxHitPoints * tuning.fleeBelowPercent;
}

MonsterTurnPlan planMonsterTurn(const MonsterTurnSituation& situation)
{
    return TurnPlanner{situation}.plan();
}

} // namespace dungeon

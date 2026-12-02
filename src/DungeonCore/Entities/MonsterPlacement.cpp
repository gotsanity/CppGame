#include "Entities/MonsterPlacement.h"

#include "World/LineOfSight.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace dungeon {

std::vector<Position> chooseMonsterSquares(
    const Floor& floor, Position start, int count, int safeDistance, RandomSource& random)
{
    const Region* startRegion = floor.regionAt(start);
    std::vector<Position> outsideStartRegion;
    std::vector<Position> anywhere;
    for (int y = 0; y < floor.height(); ++y) {
        for (int x = 0; x < floor.width(); ++x) {
            const Position square{x, y};
            if (floor.tileAt(square) != Tile::Floor || gridDistance(square, start) < safeDistance) {
                continue;
            }
            anywhere.push_back(square);
            if (startRegion == nullptr || floor.regionAt(square) != startRegion) {
                outsideStartRegion.push_back(square);
            }
        }
    }
    // A single-region floor (e.g. one big cave) has nothing outside the start region.
    std::vector<Position> candidates =
        static_cast<int>(outsideStartRegion.size()) >= count ? std::move(outsideStartRegion) : std::move(anywhere);

    // Partial Fisher-Yates: the first `count` squares are a uniform random pick.
    std::vector<Position> chosen;
    for (std::size_t i = 0; i < candidates.size() && static_cast<int>(chosen.size()) < count; ++i) {
        const auto pick = static_cast<std::size_t>(random.uniformInt(static_cast<int>(i), static_cast<int>(candidates.size()) - 1));
        std::swap(candidates[i], candidates[pick]);
        chosen.push_back(candidates[i]);
    }
    return chosen;
}

ChallengeRating maxSpawnChallengeRating(int depth, const MonsterScalingSettings& scaling)
{
    constexpr int eighthsPerWhole = 8;
    return ChallengeRating{std::max(1, depth * eighthsPerWhole / scaling.depthsPerChallengeRating)};
}

std::vector<std::size_t> spawnableMonsters(
    const std::vector<MonsterDefinition>& definitions, int depth, const MonsterScalingSettings& scaling)
{
    const ChallengeRating limit = maxSpawnChallengeRating(depth, scaling);
    std::vector<std::size_t> eligible;
    for (std::size_t i = 0; i < definitions.size(); ++i) {
        if (definitions[i].challengeRating <= limit) {
            eligible.push_back(i);
        }
    }
    return eligible;
}

} // namespace dungeon

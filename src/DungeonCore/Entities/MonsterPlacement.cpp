#include "Entities/MonsterPlacement.h"

#include "World/LineOfSight.h"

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

} // namespace dungeon

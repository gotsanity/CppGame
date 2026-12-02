// The shared, generator-agnostic guarantee suite (spec #1, "Seam 2"). Every FloorGenerator runs
// through every test here across many seeds and depths.
//
// To add a generator: add one line to `allGenerators()` below.

#include "Support/FloorChecks.h"
#include "World/FloorGenerator.h"
#include "World/RoomsAndCorridorsGenerator.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace dungeon::test {
namespace {

struct GeneratorCase {
    std::string name;
    std::function<std::unique_ptr<FloorGenerator>()> make;
    bool roomBased = false; // room-based floors must contain at least one loop

    friend std::ostream& operator<<(std::ostream& out, const GeneratorCase& c) { return out << c.name; }
};

template <typename T>
GeneratorCase generator(std::string name, bool roomBased)
{
    return {std::move(name), [] { return std::make_unique<T>(); }, roomBased};
}

std::vector<GeneratorCase> allGenerators()
{
    return {
        generator<RoomsAndCorridorsGenerator>("RoomsAndCorridors", /*roomBased=*/true),
    };
}

constexpr std::uint64_t seedCount = 60;
constexpr int maxDepth = 4;

class FloorGeneratorGuarantees : public ::testing::TestWithParam<GeneratorCase> {
protected:
    // Calls `check` with a freshly generated floor for every seed/depth combination.
    template <typename Check>
    void forEachFloor(Check check) const
    {
        const auto generator = GetParam().make();
        const FloorSettings settings{};
        for (std::uint64_t seed = 0; seed < seedCount; ++seed) {
            for (int depth = 1; depth <= maxDepth; ++depth) {
                SCOPED_TRACE("seed " + std::to_string(seed) + ", depth " + std::to_string(depth));
                check(generator->generate(seed, depth, settings));
                if (::testing::Test::HasFailure()) {
                    return; // one failing floor is enough to report
                }
            }
        }
    }
};

TEST_P(FloorGeneratorGuarantees, EveryWalkableSquareIsReachableFromTheStart)
{
    forEachFloor([](const GeneratedFloor& generated) {
        const Floor& floor = generated.floor;
        ASSERT_TRUE(floor.isWalkable(generated.start));
        const Grid<int> distance = pathDistances(floor, generated.start);
        for (int y = 0; y < floor.height(); ++y) {
            for (int x = 0; x < floor.width(); ++x) {
                const Position square{x, y};
                if (floor.isWalkable(square)) {
                    ASSERT_NE(distance[square], unreachable) << "square (" << x << ", " << y << ") is cut off";
                }
            }
        }
    });
}

TEST_P(FloorGeneratorGuarantees, ThereIsExactlyOneDownStairAtTheReportedPosition)
{
    forEachFloor([](const GeneratedFloor& generated) {
        const std::vector<Position> stairs = squaresWithTile(generated.floor, Tile::DownStair);
        ASSERT_EQ(stairs.size(), 1u);
        EXPECT_EQ(stairs.front(), generated.downStair);
    });
}

TEST_P(FloorGeneratorGuarantees, TheDownStairIsInTheRegionFarthestFromTheStart)
{
    forEachFloor([](const GeneratedFloor& generated) {
        const Floor& floor = generated.floor;
        ASSERT_GE(floor.regions().size(), 2u);
        const Region* stairRegion = floor.regionAt(generated.downStair);
        ASSERT_NE(stairRegion, nullptr) << "the down-stair must be inside a room or region";

        // A region's distance is the path distance to its nearest square.
        const Grid<int> distance = pathDistances(floor, generated.start);
        auto regionDistance = [&](const Region& region) {
            int nearest = unreachable;
            for (const Position tile : region.tiles) {
                nearest = std::min(nearest, distance[tile]);
            }
            return nearest;
        };
        int farthest = 0;
        for (const Region& region : floor.regions()) {
            farthest = std::max(farthest, regionDistance(region));
        }
        EXPECT_EQ(regionDistance(*stairRegion), farthest);
        EXPECT_GT(farthest, 0) << "the down-stair must not be in the start region";
    });
}

INSTANTIATE_TEST_SUITE_P(AllGenerators, FloorGeneratorGuarantees, ::testing::ValuesIn(allGenerators()),
                         [](const auto& info) { return info.param.name; });

} // namespace
} // namespace dungeon::test

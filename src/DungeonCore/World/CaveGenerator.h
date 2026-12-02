#pragma once

#include "World/FloorGenerator.h"

namespace dungeon {

// Cellular-automata caves: fills the floor with random rock (settings.caves.fillPercent), smooths
// it into organic caverns, joins every disconnected pocket with orthogonal tunnels, then splits
// the open ground into Cave regions (one per settings.caves.regionSize square sector) for stairs
// placement and reveal. Every walkable square of a cave floor belongs to a Cave region.
class CaveGenerator final : public FloorGenerator {
public:
    GeneratedFloor generate(std::uint64_t seed, int depth, const FloorSettings& settings) const override;
};

} // namespace dungeon

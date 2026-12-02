#pragma once

#include "World/FloorGenerator.h"

namespace dungeon {

// Room placement + MST: scatters non-overlapping rectangular rooms, joins them with a minimum
// spanning tree of L-shaped corridors, then adds extra corridors between neighbouring rooms
// (settings.loopPercent) so the floor has loops.
class RoomsAndCorridorsGenerator final : public FloorGenerator {
public:
    GeneratedFloor generate(std::uint64_t seed, int depth, const FloorSettings& settings) const override;
};

} // namespace dungeon

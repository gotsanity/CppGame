#pragma once

#include "World/FloorGenerator.h"

namespace dungeon {

// Binary space partition: splits the whole floor into sections (largest first, up to
// settings.rooms.maxRooms of them), puts one room in each, joins the two halves of every split by
// a corridor between their nearest rooms, then adds loop corridors between rooms in touching
// sections (settings.loopPercent, the same tunable as the room placement + MST generator).
// Room sizes come from settings.rooms.minSize/maxSize.
class BspGenerator final : public FloorGenerator {
public:
    GeneratedFloor generate(std::uint64_t seed, int depth, const FloorSettings& settings) const override;
};

} // namespace dungeon

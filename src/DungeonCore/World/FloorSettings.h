#pragma once

namespace dungeon {

// Tuning for floor generation, held in Game's Settings (Settings::floor) so the JSON config
// (ticket 04) can fill it. Every generator reads the shared fields; generator-specific fields
// live in their own sub-struct. Every field keeps a sensible default.
struct FloorSettings {
    // Floors are bigger than the map view; the view scrolls (ticket 03).
    int width = 160;
    int height = 60;

    // Extra corridors added after the spanning tree, as a percentage of the possible links
    // between neighbouring rooms (spec: about 15-25%). Used by the room-based generators.
    int loopPercent = 20;

    // Room placement (room placement + MST generator; BSP may reuse the size limits).
    struct Rooms {
        int minSize = 4; // interior width/height, in squares
        int maxSize = 12;
        int maxRooms = 30;
        int placementAttempts = 300;

        friend bool operator==(const Rooms&, const Rooms&) = default;
    } rooms;

    // Cellular-automata caves.
    struct Caves {
        int fillPercent = 45;     // chance each square starts as rock, before smoothing
        int smoothingPasses = 4;  // cellular-automata steps (a square becomes rock with 5+ rock neighbours)
        int regionSize = 20;      // side of the square sectors the open ground is split into as Cave regions

        friend bool operator==(const Caves&, const Caves&) = default;
    } caves;

    // How often each generator builds a floor: relative weights for the per-floor roll in
    // World/FloorGeneratorSelection.h (0 = never). config.json's "floor.generators" sets these by
    // the names in that file's table. A new generator adds one field here.
    struct GeneratorWeights {
        int roomsAndCorridors = 1;
        int bsp = 1;
        int caves = 1;

        friend bool operator==(const GeneratorWeights&, const GeneratorWeights&) = default;
    } generatorWeights;

    friend bool operator==(const FloorSettings&, const FloorSettings&) = default;
};

} // namespace dungeon

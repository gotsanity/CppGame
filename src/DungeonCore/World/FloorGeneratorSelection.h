#pragma once

#include "World/FloorGenerator.h"
#include "World/FloorSettings.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace dungeon {

// One generator a floor can be built with.
struct FloorGeneratorOption {
    std::string_view name;                       // its key in config.json's "floor.generators"
    int FloorSettings::GeneratorWeights::*weight; // its weight in FloorSettings::generatorWeights
    const FloorGenerator& generator;
};

// Every generator, in a fixed order. To add one: a weight field in FloorSettings::GeneratorWeights
// and one entry in the table in FloorGeneratorSelection.cpp; config parsing follows the table.
std::span<const FloorGeneratorOption> floorGeneratorOptions();

// The generator for the floor with this seed and depth: a roll weighted by
// settings.generatorWeights. A pure function: the same seed, depth and weights always choose the
// same generator. At least one weight must be positive.
const FloorGeneratorOption& chooseFloorGenerator(std::uint64_t floorSeed, int depth, const FloorSettings& settings);

// Builds the floor with the chosen generator.
GeneratedFloor generateFloor(std::uint64_t floorSeed, int depth, const FloorSettings& settings);

} // namespace dungeon

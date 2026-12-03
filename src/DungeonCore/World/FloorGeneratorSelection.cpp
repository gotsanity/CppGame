#include "World/FloorGeneratorSelection.h"

#include "World/BspGenerator.h"
#include "World/CaveGenerator.h"
#include "World/RoomLayout.h"
#include "World/RoomsAndCorridorsGenerator.h"

#include <array>
#include <cassert>
#include <stdexcept>

namespace dungeon {

namespace {

const RoomsAndCorridorsGenerator roomsAndCorridors;
const BspGenerator bsp;
const CaveGenerator caves;

const std::array options{
    FloorGeneratorOption{"roomsAndCorridors", &FloorSettings::GeneratorWeights::roomsAndCorridors, roomsAndCorridors},
    FloorGeneratorOption{"bsp", &FloorSettings::GeneratorWeights::bsp, bsp},
    FloorGeneratorOption{"caves", &FloorSettings::GeneratorWeights::caves, caves},
};

// Keeps the selection roll independent of the layout the generator then draws from the same seed.
constexpr std::uint64_t selectionSalt = 0x5E1EC7106E4E7A7Eull;

} // namespace

std::span<const FloorGeneratorOption> floorGeneratorOptions()
{
    return options;
}

const FloorGeneratorOption& chooseFloorGenerator(std::uint64_t floorSeed, int depth, const FloorSettings& settings)
{
    std::uint64_t total = 0;
    for (const FloorGeneratorOption& option : options) {
        const int weight = settings.generatorWeights.*option.weight;
        assert(weight >= 0);
        total += static_cast<std::uint64_t>(weight);
    }
    if (total == 0) {
        throw std::invalid_argument("chooseFloorGenerator: every generator weight is zero");
    }
    std::uint64_t roll = rooms::mixSeed(floorSeed ^ selectionSalt, depth) % total;
    for (const FloorGeneratorOption& option : options) {
        const auto weight = static_cast<std::uint64_t>(settings.generatorWeights.*option.weight);
        if (roll < weight) {
            return option;
        }
        roll -= weight;
    }
    return options.back(); // unreachable: the rolls cover exactly `total`
}

GeneratedFloor generateFloor(std::uint64_t floorSeed, int depth, const FloorSettings& settings)
{
    return chooseFloorGenerator(floorSeed, depth, settings).generator.generate(floorSeed, depth, settings);
}

} // namespace dungeon

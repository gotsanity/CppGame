#include "Core/SeededRandom.h"

#include <cassert>

namespace dungeon {

SeededRandom::SeededRandom(std::uint64_t seed)
    : seed_{seed}
    , engine_{seed}
{
}

int SeededRandom::uniformInt(int min, int max)
{
    assert(min <= max);
    return std::uniform_int_distribution<int>{min, max}(engine_);
}

} // namespace dungeon

#include "Core/ScriptedRandom.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace dungeon {

void ScriptedRandom::force(int min, int max, int value)
{
    if (min > max || value < min || value > max) {
        throw std::invalid_argument{"forced value " + std::to_string(value) + " is outside [" + std::to_string(min)
            + ", " + std::to_string(max) + "]"};
    }
    forced_.push_back({min, max, value});
}

int ScriptedRandom::uniformInt(int min, int max)
{
    const auto found = std::find_if(forced_.begin(), forced_.end(),
        [&](const Forced& forced) { return forced.min == min && forced.max == max; });
    if (found == forced_.end()) {
        return fallback_.uniformInt(min, max);
    }
    const int value = found->value;
    forced_.erase(found);
    return value;
}

} // namespace dungeon

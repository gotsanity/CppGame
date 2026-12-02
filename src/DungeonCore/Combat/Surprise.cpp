#include "Combat/Surprise.h"

namespace dungeon {

bool isSurprised(const SurpriseCheck& check)
{
    return !check.targetAware;
}

} // namespace dungeon

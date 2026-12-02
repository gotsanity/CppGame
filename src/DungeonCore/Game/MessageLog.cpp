#include "Game/MessageLog.h"

#include <utility>

namespace dungeon {

void MessageLog::add(std::string line)
{
    lines_.push_back(std::move(line));
}

} // namespace dungeon

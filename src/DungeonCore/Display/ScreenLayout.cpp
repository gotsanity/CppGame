#include "Display/ScreenLayout.h"

#include <algorithm>
#include <cstddef>

namespace dungeon {

std::vector<std::string> recentMessages(const std::vector<std::string>& lines, int count)
{
    const std::size_t shown = std::min(lines.size(), static_cast<std::size_t>(std::max(count, 0)));
    return {lines.end() - static_cast<std::ptrdiff_t>(shown), lines.end()};
}

} // namespace dungeon

#pragma once

#include <string>
#include <vector>

namespace dungeon {

// A rectangle of console cells. right() and bottom() are one past the last column/row.
struct ScreenRect {
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;

    constexpr int right() const { return left + width; }
    constexpr int bottom() const { return top + height; }
};

// The fixed 120x40 screen: the map view top-left, the stats panel on the right and the
// message log along the bottom, with a one-cell divider between the map and each of them.
namespace layout {
inline constexpr ScreenRect screen{0, 0, 120, 40};
inline constexpr int logLines = 6;
inline constexpr int panelWidth = 30;

inline constexpr ScreenRect messageLog{0, screen.height - logLines, screen.width, logLines};
inline constexpr ScreenRect statsPanel{screen.width - panelWidth, 0, panelWidth, messageLog.top - 1};
inline constexpr ScreenRect map{0, 0, statsPanel.left - 1, messageLog.top - 1};
} // namespace layout

// The last `count` lines of a message log, oldest first, so the newest is drawn at the bottom.
std::vector<std::string> recentMessages(const std::vector<std::string>& lines, int count);

} // namespace dungeon

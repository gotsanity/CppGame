#pragma once

#include <string>
#include <vector>

namespace dungeon {

// The player-facing message log (including, later, dice-roll lines). Oldest first.
class MessageLog {
public:
    void add(std::string line);

    const std::vector<std::string>& lines() const { return lines_; }

private:
    std::vector<std::string> lines_;
};

} // namespace dungeon

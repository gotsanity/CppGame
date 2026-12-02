#pragma once

#include <stdexcept>
#include <string>

namespace dungeon {

// Invalid or missing data. Startup stops with what(), which reads like
//   config.json: field 'monsterWanderIntervalMs.min': expected an integer, got a string
// file(), field() and problem() are also available separately; field() is empty for file-level
// problems (missing file, malformed JSON).
class ContentError : public std::runtime_error {
public:
    ContentError(std::string file, std::string field, std::string problem);

    const std::string& file() const { return file_; }
    const std::string& field() const { return field_; }
    const std::string& problem() const { return problem_; }

private:
    std::string file_;
    std::string field_;
    std::string problem_;
};

} // namespace dungeon

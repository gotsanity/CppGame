#include "Data/ContentError.h"

#include <utility>

namespace dungeon {

namespace {

std::string describe(const std::string& file, const std::string& field, const std::string& problem)
{
    if (field.empty()) {
        return file + ": " + problem;
    }
    return file + ": field '" + field + "': " + problem;
}

} // namespace

ContentError::ContentError(std::string file, std::string field, std::string problem)
    : std::runtime_error{describe(file, field, problem)}
    , file_{std::move(file)}
    , field_{std::move(field)}
    , problem_{std::move(problem)}
{
}

} // namespace dungeon

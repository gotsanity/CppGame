#pragma once

#include "Data/ContentSet.h"

#include <filesystem>
#include <functional>
#include <map>
#include <string>

namespace dungeon {

// The raw text of each data file, keyed by file name (e.g. "config.json").
using ContentFiles = std::map<std::string, std::string, std::less<>>;

// Parses and validates the data files into a ContentSet.
// Throws ContentError (Data/ContentError.h) naming the file and field on any problem.
ContentSet loadContent(const ContentFiles& files);

// Reads every data file the loader knows about from `directory`, then calls loadContent.
ContentSet loadContentDirectory(const std::filesystem::path& directory);

} // namespace dungeon

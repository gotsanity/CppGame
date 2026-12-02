#pragma once

#include "Graveyard/RunRecord.h"

#include <filesystem>
#include <string>
#include <vector>

namespace dungeon {

// What could be read from a graveyard file: the good records, in file order, plus a note for
// every line that had to be skipped.
struct GraveyardContents {
    std::vector<RunRecord> records;
    std::vector<std::string> notes; // e.g. "line 3 skipped: not valid JSON"
};

// Appends `record` to the graveyard file at `path` as one JSON line, creating the file if needed.
// Throws std::runtime_error if the file can't be opened for writing.
void appendRecord(const std::filesystem::path& path, const RunRecord& record);

// Reads every record from the graveyard file at `path`. A missing file is an empty graveyard;
// blank lines are ignored; a line that isn't a valid record is skipped with a note. Never throws
// for bad content.
GraveyardContents readGraveyard(const std::filesystem::path& path);

// The high-score order: deepest floor first, then higher level, then more gold. Runs that tie on
// all three keep their recorded order.
std::vector<RunRecord> rankHighScores(std::vector<RunRecord> records);

} // namespace dungeon

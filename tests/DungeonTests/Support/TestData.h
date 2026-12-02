#pragma once

#include <filesystem>
#include <string_view>

namespace dungeon::test {

// The build copies JSON next to DungeonTests.exe (see DungeonTests.vcxproj):
//   tests/DungeonTests/Fixtures/<name>/*.json  ->  <exe dir>/testdata/fixtures/<name>/
//   data/*.json (the real game data)            ->  <exe dir>/testdata/game/
// main() records the exe directory before any test runs.
inline std::filesystem::path& testExecutableDirectory()
{
    static std::filesystem::path directory;
    return directory;
}

// A fixture directory: one small content set, e.g. fixtureDirectory("minimal").
inline std::filesystem::path fixtureDirectory(std::string_view name)
{
    return testExecutableDirectory() / "testdata" / "fixtures" / name;
}

// The shipped game data, so tests can check the real files load.
inline std::filesystem::path shippedGameDataDirectory()
{
    return testExecutableDirectory() / "testdata" / "game";
}

} // namespace dungeon::test

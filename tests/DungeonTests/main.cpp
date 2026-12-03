#include "Support/TestData.h"

#include <gtest/gtest.h>

#include <filesystem>

int main(int argc, char** argv)
{
    // Fixtures are found relative to the exe, so tests work from any working directory.
    dungeon::test::testExecutableDirectory() = std::filesystem::absolute(argv[0]).parent_path();

    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

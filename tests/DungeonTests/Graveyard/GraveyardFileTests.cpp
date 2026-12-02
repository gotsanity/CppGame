// The graveyard file: one line per finished run, appended on death and read back for the
// title screen's high-score view. Each test works on its own temp file.

#include "Graveyard/Graveyard.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace dungeon::test {
namespace {

// A fresh, empty temp path per test (removed again afterwards).
class GraveyardFile : public ::testing::Test {
protected:
    void SetUp() override
    {
        const ::testing::TestInfo* info = ::testing::UnitTest::GetInstance()->current_test_info();
        path_ = std::filesystem::temp_directory_path()
            / (std::string{"dungeon-graveyard-"} + info->name() + ".jsonl");
        std::filesystem::remove(path_);
    }
    void TearDown() override { std::filesystem::remove(path_); }

    void writeRaw(const std::string& text) const
    {
        std::ofstream out{path_, std::ios::binary};
        out << text;
    }

    std::filesystem::path path_;
};

RunRecord goblinVictim()
{
    return RunRecord{4, 3, "Fighter", "Dwarf", "goblin", 57, 123456789012345ull};
}

TEST_F(GraveyardFile, AnAppendedRecordReadsBack)
{
    appendRecord(path_, goblinVictim());

    const GraveyardContents contents = readGraveyard(path_);

    ASSERT_EQ(contents.records.size(), 1u);
    EXPECT_EQ(contents.records[0], goblinVictim());
    EXPECT_TRUE(contents.notes.empty());
}

TEST_F(GraveyardFile, EachRunAddsOneLineAndEarlierRunsAreKept)
{
    RunRecord second{9, 6, "Wizard", "Elf", "ogre", 410, 7ull};
    appendRecord(path_, goblinVictim());
    appendRecord(path_, second);

    const GraveyardContents contents = readGraveyard(path_);

    ASSERT_EQ(contents.records.size(), 2u);
    EXPECT_EQ(contents.records[0], goblinVictim());
    EXPECT_EQ(contents.records[1], second);
}

TEST_F(GraveyardFile, AMissingFileIsAnEmptyGraveyard)
{
    const GraveyardContents contents = readGraveyard(path_);

    EXPECT_TRUE(contents.records.empty());
    EXPECT_TRUE(contents.notes.empty());
}

TEST_F(GraveyardFile, ARunWithNoSeedReadsBackWithoutOne)
{
    RunRecord unseeded = goblinVictim();
    unseeded.seed.reset();
    appendRecord(path_, unseeded);

    EXPECT_EQ(readGraveyard(path_).records.at(0), unseeded);
}

TEST_F(GraveyardFile, TheLargestSeedSurvivesTheRoundTrip)
{
    RunRecord record = goblinVictim();
    record.seed = 18446744073709551615ull;
    appendRecord(path_, record);

    EXPECT_EQ(readGraveyard(path_).records.at(0).seed, record.seed);
}

TEST_F(GraveyardFile, CorruptLinesAreSkippedWithANoteAndGoodLinesStillRead)
{
    appendRecord(path_, goblinVictim());
    {
        std::ofstream out{path_, std::ios::binary | std::ios::app};
        out << "{\"deepestFloor\": 3, \"lev\n";                   // cut off mid-write
        out << "\n";                                            // blank: ignored, no note
        out << "[1, 2, 3]\n";                                   // JSON, but not a record
        out << "{\"deepestFloor\": \"deep\", \"level\": 1}\n";  // wrong types, missing fields
    }
    appendRecord(path_, goblinVictim());

    const GraveyardContents contents = readGraveyard(path_);

    ASSERT_EQ(contents.records.size(), 2u);
    ASSERT_EQ(contents.notes.size(), 3u);
    EXPECT_NE(contents.notes[0].find("line 2"), std::string::npos) << contents.notes[0];
    EXPECT_NE(contents.notes[1].find("line 4"), std::string::npos) << contents.notes[1];
    EXPECT_NE(contents.notes[2].find("line 5"), std::string::npos) << contents.notes[2];
}

TEST_F(GraveyardFile, AFileOfGarbageGivesNoRecordsAndDoesNotThrow)
{
    constexpr char garbage[] = "\x00\xff\xfe garbage\r\nmore\x01";
    writeRaw(std::string{garbage, sizeof garbage - 1});

    GraveyardContents contents;
    EXPECT_NO_THROW(contents = readGraveyard(path_));
    EXPECT_TRUE(contents.records.empty());
    EXPECT_EQ(contents.notes.size(), 2u);
}

TEST_F(GraveyardFile, WindowsLineEndingsAreAccepted)
{
    writeRaw("{\"deepestFloor\":2,\"level\":1,\"class\":\"Rogue\",\"race\":\"Human\",\"killer\":\"rat\","
             "\"gold\":3,\"seed\":99}\r\n");

    const GraveyardContents contents = readGraveyard(path_);

    ASSERT_EQ(contents.records.size(), 1u);
    EXPECT_EQ(contents.records[0].className, "Rogue");
    EXPECT_TRUE(contents.notes.empty());
}

} // namespace
} // namespace dungeon::test

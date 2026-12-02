// merchant.json (what the merchant may sell) and config.json's "merchant" section (sell ratio).

#include "Support/MerchantTestSupport.h"
#include "Support/TestGame.h"

#include "Data/ContentError.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <string>

namespace dungeon::test {
namespace {

using ::testing::HasSubstr;

std::string configWithMerchant(const std::string& merchantSection)
{
    return R"({ "ticksPerSecond": 20, "moveIntervalMs": 150, "chordWindowMs": 60,
        "monsterWanderIntervalMs": { "min": 500, "max": 1000 }, "merchant": )"
        + merchantSection + " }";
}

ContentSet loadMerchant(const std::string& merchantJson, const std::string& merchantSection = "{}")
{
    return loadContent(ContentFiles{{"config.json", configWithMerchant(merchantSection)},
        {"items.json", tradeItemsFile()}, {"merchant.json", merchantJson}});
}

ContentError loadExpectingError(const std::string& merchantJson, const std::string& merchantSection = "{}")
{
    try {
        loadMerchant(merchantJson, merchantSection);
    }
    catch (const ContentError& error) {
        return error;
    }
    ADD_FAILURE() << "expected ContentError";
    return ContentError{"", "", ""};
}

TEST(MerchantConfig, TheSellRatioAndFloorIntervalAreLoaded)
{
    const ContentSet content =
        loadMerchant(merchantFile(1, wareJson("potion")), R"({ "sellRatio": 0.25, "everyFloors": 3 })");

    EXPECT_DOUBLE_EQ(content.settings.merchant.sellRatio, 0.25);
    EXPECT_EQ(content.settings.merchant.everyFloors, 3);
}

TEST(MerchantConfig, TheSellRatioMustBeBelowOne)
{
    const ContentError error = loadExpectingError(merchantFile(1, wareJson("potion")), R"({ "sellRatio": 1 })");

    EXPECT_EQ(error.file(), "config.json");
    EXPECT_EQ(error.field(), "merchant.sellRatio");
}

TEST(MerchantConfig, TheSellRatioMustBeAboveZero)
{
    const ContentError error = loadExpectingError(merchantFile(1, wareJson("potion")), R"({ "sellRatio": 0 })");

    EXPECT_EQ(error.field(), "merchant.sellRatio");
}

TEST(MerchantConfig, TheSellRatioMustBeANumber)
{
    const ContentError error =
        loadExpectingError(merchantFile(1, wareJson("potion")), R"({ "sellRatio": "half" })");

    EXPECT_EQ(error.field(), "merchant.sellRatio");
    EXPECT_THAT(error.problem(), HasSubstr("number"));
}

TEST(MerchantWaresData, AreLoadedFromMerchantJson)
{
    const ContentSet content = loadMerchant(merchantFile(3, wareJson("potion", 2) + ", " + wareJson("sword", 1, 10)));

    EXPECT_EQ(content.merchant.stockSize, 3);
    ASSERT_EQ(content.merchant.wares.size(), 2u);
    EXPECT_EQ(content.items[content.merchant.wares[0].item].id, "potion");
    EXPECT_EQ(content.merchant.wares[0].quantity, 2);
    EXPECT_EQ(content.merchant.wares[1].minDepth, 10);
}

TEST(MerchantWaresData, AnUnknownItemIsRejected)
{
    const ContentError error = loadExpectingError(merchantFile(1, wareJson("spoon")));

    EXPECT_EQ(error.file(), "merchant.json");
    EXPECT_EQ(error.field(), "wares[0].item");
}

TEST(MerchantWaresData, AWareNeedsAPrice)
{
    const ContentError error = loadExpectingError(merchantFile(1, wareJson("rock")));

    EXPECT_EQ(error.field(), "wares[0].item");
    EXPECT_THAT(error.problem(), HasSubstr("no value"));
}

TEST(MerchantData, TheShippedMerchantLoads)
{
    const ContentSet content = loadContentDirectory(shippedGameDataDirectory());

    EXPECT_GT(content.merchant.stockSize, 0);
    EXPECT_FALSE(content.merchant.wares.empty());
    EXPECT_GT(content.settings.merchant.sellRatio, 0.0);
    EXPECT_LT(content.settings.merchant.sellRatio, 1.0);
}

} // namespace
} // namespace dungeon::test

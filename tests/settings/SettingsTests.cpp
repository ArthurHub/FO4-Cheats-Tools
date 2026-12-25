#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <string>
#include <vector>

#include "settings/GlobalIndex.h"
#include "settings/SettingIndex.h"
#include "settings/SettingValues.h"

using namespace cheats_tools::settings;
using Catch::Matchers::WithinAbs;
using cheats_tools::search::SearchQuery;

namespace
{
    /**
     * A slider's range as text, "min..max by step, decimals".
     */
    std::string rangeText(const double start, const double now, const bool whole)
    {
        const auto range = rangeFor(start, now, whole);
        return valueText(range.min) + ".." + valueText(range.max) + " by " + valueText(range.step) + ", " + std::to_string(range.decimals);
    }

    std::vector<std::string> globalNames(const GlobalIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> names;
        for (const auto place : places) {
            names.push_back(index.globals()[place].editorId);
        }
        return names;
    }

    std::vector<std::string> settingNames(const SettingIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> names;
        for (const auto place : places) {
            names.push_back(index.settings()[place].name);
        }
        return names;
    }
}

TEST_CASE("Setting values: a value's text is read back as the same value, of its kind only")
{
    for (const SettingValue& value : std::vector<SettingValue>{ 0.3f, 1.0e-7f, -12.5f, true, false, std::int32_t{ -7 }, std::uint32_t{ 4'000'000'000 }, std::string("Yes, 1") }) {
        CHECK(parseValue(value, valueText(value)) == value);
    }
    CHECK(parseValue(true, "1") == SettingValue(true));
    CHECK(parseValue(true, "0") == SettingValue(false));
    CHECK_FALSE(parseValue(true, "yes"));
    CHECK_FALSE(parseValue(1.0f, ""));
    CHECK_FALSE(parseValue(1.0f, "2x"));
    CHECK_FALSE(parseValue(1.0f, "inf"));
    CHECK_FALSE(parseValue(std::int32_t{ 1 }, "2.5"));
    CHECK_FALSE(parseValue(std::uint32_t{ 1 }, "-2"));
}

TEST_CASE("Setting values: two small floats are not one, and one written and read back is")
{
    CHECK(sameValue(0.1f + 0.2f, 0.3f));
    CHECK(sameValue(0.0f, 0.0f));
    CHECK_FALSE(sameValue(0.00001f, 0.00002f));
    CHECK_FALSE(sameValue(0.0f, 0.00001f));
    CHECK_FALSE(sameValue(1.0f, std::int32_t{ 1 }));
    CHECK(sameValue(std::string("a"), std::string("a")));
}

TEST_CASE("Setting values: a slider's range goes to a round number at least twice the value, and below 0 for a negative one")
{
    CHECK(rangeText(0.0, 0.0, true) == "0..10 by 1, 0");
    CHECK(rangeText(4.0, 4.0, true) == "0..10 by 1, 0");
    CHECK(rangeText(45.0, 45.0, true) == "0..100 by 1, 0");
    CHECK(rangeText(100.0, 100.0, true) == "0..200 by 1, 0");
    CHECK(rangeText(200.0, 45.0, true) == "0..500 by 10, 0");
    CHECK(rangeText(-1.0, 3.0, true) == "-10..10 by 1, 0");

    CHECK(rangeText(0.0, 0.0, false) == "0..1 by 0.01, 2");
    CHECK(rangeText(1.0, 1.0, false) == "0..2 by 0.01, 2");
    CHECK(rangeText(90.0, 90.0, false) == "0..200 by 1, 0");
    CHECK(rangeText(90.0, 90.25, false) == "0..200 by 1, 2");
    CHECK(rangeText(-0.3, -0.3, false) == "-1..1 by 0.01, 2");
}

TEST_CASE("Globals: by editor ID, those of a plugin, found by a word, the whole ID or a form ID")
{
    const GlobalIndex index{ { "Fallout4.esm", "Empty.esp", "Mod.esp" },
        { { .formId = 0x0002A1B2, .plugin = 0, .localId = 0x2A1B2, .editorId = "WorkshopRatingFood" },
            { .formId = 0x07000801, .plugin = 2, .localId = 0x801, .editorId = "aMod_DebugOn" },
            { .formId = 0x0000003A, .plugin = 0, .localId = 0x3A, .editorId = "TimeScale", .constant = true } } };

    CHECK(index.sources() == std::vector<std::size_t>{ 0, 2 });
    CHECK(globalNames(index, index.find(std::nullopt, {})) == std::vector<std::string>{ "aMod_DebugOn", "TimeScale", "WorkshopRatingFood" });
    CHECK(globalNames(index, index.find(0, {})) == std::vector<std::string>{ "TimeScale", "WorkshopRatingFood" });
    CHECK(globalNames(index, index.find(std::nullopt, SearchQuery("scale"))) == std::vector<std::string>{ "TimeScale" });
    CHECK(globalNames(index, index.find(std::nullopt, SearchQuery("timescale"))) == std::vector<std::string>{ "TimeScale" });
    CHECK(globalNames(index, index.find(std::nullopt, SearchQuery("0801"))) == std::vector<std::string>{ "aMod_DebugOn" });
    CHECK(index.find(1, {}).empty());
}

TEST_CASE("Settings: the first letter of a name is its kind, and only a game setting that is no color is edited")
{
    CHECK(settingKind("fJumpHeightMin") == SettingKind::Decimal);
    CHECK(settingKind("iMaxCrimeDistance") == SettingKind::Whole);
    CHECK(settingKind("uGridsToLoad:General") == SettingKind::Whole);
    CHECK(settingKind("bUseRecoil:VR") == SettingKind::Switch);
    CHECK(settingKind("sYes") == SettingKind::Text);
    CHECK(settingKind("SLocalSavePath:General") == SettingKind::Text);
    CHECK(settingKind("rColor") == SettingKind::Color);
    CHECK_FALSE(settingKind("xOther"));
    CHECK_FALSE(settingKind(""));

    CHECK(Setting{ .name = "fJumpHeightMin" }.editable());
    CHECK_FALSE(Setting{ .name = "rColor", .kind = SettingKind::Color }.editable());
    CHECK_FALSE(Setting{ .name = "fA:B", .source = SettingSource::Ini }.editable());
}

TEST_CASE("Settings: by name, those of a source and a kind, found by a word, the whole name or an INI section")
{
    const SettingIndex index({ { .name = "sYes", .kind = SettingKind::Text },
        { .name = "fJumpHeightMin" },
        { .name = "fDefaultWorldFOV:Display", .source = SettingSource::Ini },
        { .name = "bSaveOnPause:SaveGame", .source = SettingSource::Preference, .kind = SettingKind::Switch } });

    CHECK(settingNames(index, index.find(std::nullopt, std::nullopt, {})) ==
          std::vector<std::string>{ "bSaveOnPause:SaveGame", "fDefaultWorldFOV:Display", "fJumpHeightMin", "sYes" });
    CHECK(settingNames(index, index.find(SettingSource::Game, std::nullopt, {})) == std::vector<std::string>{ "fJumpHeightMin", "sYes" });
    CHECK(settingNames(index, index.find(std::nullopt, SettingKind::Decimal, {})) == std::vector<std::string>{ "fDefaultWorldFOV:Display", "fJumpHeightMin" });
    CHECK(settingNames(index, index.find(std::nullopt, std::nullopt, SearchQuery("jump height"))) == std::vector<std::string>{ "fJumpHeightMin" });
    CHECK(settingNames(index, index.find(std::nullopt, std::nullopt, SearchQuery("fjumph"))) == std::vector<std::string>{ "fJumpHeightMin" });
    CHECK(settingNames(index, index.find(std::nullopt, std::nullopt, SearchQuery("display"))) == std::vector<std::string>{ "fDefaultWorldFOV:Display" });
}

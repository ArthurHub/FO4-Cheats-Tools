#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "world/WeatherList.h"

using namespace cheats_tools;
using namespace cheats_tools::world;

namespace
{
    WeatherRecord record(const std::string& editorId, const WeatherKind kind, const std::uint32_t formId = 0)
    {
        return { .plugin = "Fallout4.esm", .localId = formId, .formId = formId, .editorId = editorId, .kind = kind };
    }
}

TEST_CASE("WeatherList: a weather is named by its editor ID, else by its plugin and form ID")
{
    CHECK(weatherName(record("CommonwealthClear", WeatherKind::Clear, 0x2B52A)) == "CommonwealthClear");
    CHECK(weatherName(record("", WeatherKind::Clear, 0x2B52A)) == "Fallout4.esm:0x2b52a");
}

TEST_CASE("WeatherList: by kind in the design's order, then by name ignoring case, with each kind's count")
{
    const WeatherList list({ record("rainB", WeatherKind::Rain, 1),
        record("ClearB", WeatherKind::Clear, 2),
        record("Storm", WeatherKind::Storm, 3),
        record("clearA", WeatherKind::Clear, 4),
        record("RainA", WeatherKind::Rain, 5),
        record("Odd", WeatherKind::Other, 6) });

    std::vector<std::string> names;
    for (const auto& weather : list.weathers()) {
        names.push_back(weather.name);
    }
    CHECK(names == std::vector<std::string>{ "clearA", "ClearB", "RainA", "rainB", "Storm", "Odd" });
    CHECK(list.counts() == std::array<std::size_t, KIND_COUNT>{ 2, 2, 0, 1, 0, 1 });
}

TEST_CASE("WeatherList: found by kind and by the words of the editor ID, and by form")
{
    const WeatherList list(
        { record("CommonwealthGSRadstorm", WeatherKind::Storm, 0x10), record("CommonwealthRain", WeatherKind::Rain, 0x20), record("CommonwealthClear", WeatherKind::Clear, 0x30) });

    CHECK(list.find(std::nullopt, search::SearchQuery()).size() == 3);
    const auto rad = list.find(std::nullopt, search::SearchQuery("rad"));
    REQUIRE(rad.size() == 1);
    CHECK(list.weathers()[rad[0]].name == "CommonwealthGSRadstorm");
    CHECK(list.find(WeatherKind::Rain, search::SearchQuery("commonwealth")).size() == 1);
    CHECK(list.find(WeatherKind::Fog, search::SearchQuery()).empty());

    const auto rain = list.byForm(0x20);
    REQUIRE(rain);
    CHECK(list.weathers()[*rain].name == "CommonwealthRain");
    CHECK_FALSE(list.byForm(0x99));
}

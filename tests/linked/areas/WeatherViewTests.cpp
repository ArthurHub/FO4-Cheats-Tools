#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/world/WeatherActions.h"
#include "areas/world/WeatherView.h"
#include "core/common/Texts.h"

using namespace cheats_tools;
using areas::world::WeatherView;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    world::WeatherRecord record(const std::string& editorId, const std::uint8_t classification, const std::uint32_t localId)
    {
        return { .plugin = "Fallout4.esm", .localId = localId, .formId = localId, .editorId = editorId, .classification = classification, .dayFogFar = 100000.0f };
    }

    /**
     * The panel with World » Weather only, over a list of a clear, two rains and a storm, CommonwealthRain showing. The
     * host records each Set and Hold, and holds as Hold the weather does.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        world::WeatherList list{ { record("CommonwealthClear", world::CLASS_PLEASANT, 0x2B52A),
            record("CommonwealthRain", world::CLASS_RAINY, 0x1CA7E4),
            record("CommonwealthMistyRainy", world::CLASS_RAINY, 0x1CD096),
            record("CommonwealthGSRadstorm", 0x18, 0x1C3D5E) } };
        std::optional<areas::world::WeatherNow> now = areas::world::WeatherNow{ .formId = 0x1CA7E4, .name = "CommonwealthRain", .plugin = "Fallout4.esm" };
        bool held = false;
        std::vector<std::pair<std::string, bool>> sets;
        std::shared_ptr<WeatherView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<WeatherView>(areas::world::WeatherHost{ .list =
                                                                                [this] {
                                                                                    return &list;
                                                                                },
                .now =
                    [this] {
                        return now;
                    },
                .held =
                    [this] {
                        return held;
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        if (actionId == areas::world::HOLD_WEATHER) {
                            held = std::get<bool>(params.at("on"));
                            onResult(actions::ActionResult::done("Held."));
                            return;
                        }
                        CHECK(actionId == areas::world::SET_WEATHER);
                        const auto weather = std::get<actions::FormRef>(params.at("weather"));
                        const auto found = std::ranges::find_if(list.weathers(), [&](const world::Weather& entry) {
                            return entry.record.plugin == weather.plugin && entry.record.localId == weather.localId;
                        });
                        REQUIRE(found != list.weathers().end());
                        sets.emplace_back(found->name, std::get<bool>(params.at("blend")));
                        onResult(actions::ActionResult::done("Set."));
                    } });
            panel.setAreas({ { .id = "world", .pages = { { .id = "weather", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * The names of the weathers the list shows.
         */
        std::vector<std::string> shownNames() const
        {
            std::vector<std::string> names;
            for (const auto place : view->shownWeathers()) {
                names.push_back(list.weathers()[place].name);
            }
            return names;
        }
    };
}

TEST_CASE("WeatherView: the Weather section's rows, then the weathers by kind in the design's order")
{
    TestSetup setup;

    CHECK(targetAt(ROW, "weather.now"));
    CHECK(targetAt(ROW, areas::world::HOLD_WEATHER));
    CHECK(targetAt(ROW, "weather.blend"));
    CHECK(targetAt(ROW, "section:clear"));
    CHECK(targetAt(ROW, "section:rain"));
    CHECK(targetAt(ROW, "section:storm"));
    CHECK_FALSE(targetAt(ROW, "section:fog"));
    CHECK(setup.shownNames() == std::vector<std::string>{ "CommonwealthClear", "CommonwealthMistyRainy", "CommonwealthRain", "CommonwealthGSRadstorm" });
}

TEST_CASE("WeatherView: a press on a weather's row sets it at once, or blended in while Blend in is on")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, "Fallout4.esm:0x2B52A");
    REQUIRE(setup.sets.size() == 1);
    CHECK(setup.sets[0] == std::pair<std::string, bool>{ "CommonwealthClear", false });

    pressTarget(setup.panel, ROW, "weather.blend");
    CHECK(setup.view->blend());
    pressTarget(setup.panel, ROW, "Fallout4.esm:0x1CA7E4");
    REQUIRE(setup.sets.size() == 2);
    CHECK(setup.sets[1] == std::pair<std::string, bool>{ "CommonwealthRain", true });
}

TEST_CASE("WeatherView: Hold the weather's switch runs it, and shows it on as the game has it")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, areas::world::HOLD_WEATHER);
    CHECK(setup.held);
    pressTarget(setup.panel, ROW, areas::world::HOLD_WEATHER);
    CHECK_FALSE(setup.held);
}

TEST_CASE("WeatherView: with no game, a weather's row runs nothing")
{
    TestSetup setup;
    setup.now.reset();
    drawFrames(setup.panel, 2);

    pressTarget(setup.panel, ROW, "Fallout4.esm:0x2B52A");
    CHECK(setup.sets.empty());
}

TEST_CASE("WeatherView: the help line says Now's plugin, and a weather's plugin and kind")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "weather.now");
    CHECK(setup.panel.helpLine().text().find("From Fallout4.esm.") != std::string::npos);

    pointAt(setup.panel, ROW, "Fallout4.esm:0x1CA7E4");
    CHECK(setup.panel.helpLine().text().find("From Fallout4.esm, a rain.") != std::string::npos);
}

TEST_CASE("WeatherView: the search finds a weather by a word of its editor ID, and counts it")
{
    TestSetup setup;

    setup.panel.setSearchQuery("rad");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "CommonwealthGSRadstorm" });
    CHECK(setup.view->search(search::SearchQuery("rain")) == 2);
}

TEST_CASE("WeatherView: Now's help line has a blend under way and the weather a blended Set made during it")
{
    TestSetup setup;
    setup.now = areas::world::WeatherNow{ .formId = 0x2B52A,
        .name = "CommonwealthClear",
        .plugin = "Fallout4.esm",
        .blendingFrom = "CommonwealthGSRadstorm",
        .blended = 0.4f,
        .next = "CommonwealthRain" };
    drawFrames(setup.panel, 2);

    pointAt(setup.panel, ROW, "weather.now");
    const auto help = setup.panel.helpLine().text();
    CHECK(help.find("Blending in from CommonwealthGSRadstorm, 40%.") != std::string::npos);
    CHECK(help.find("Next: CommonwealthRain, after the blend under way.") != std::string::npos);
}

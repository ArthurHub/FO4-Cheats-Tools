#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "../strings/TestTexts.h"
#include "TestPanel.h"
#include "areas/developer/SessionActions.h"
#include "core/common/BackgroundRead.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/FavoriteStars.h"
#include "ui/PageView.h"
#include "ui/Rows.h"
#include "ui/Theme.h"
#include "ui/ToolPanel.h"

using namespace cheats_tools;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * A registry with a switch and an action, and the panel over it with two areas: Testing with a page of each, and
     * Developer with one page of the action.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        bool switchOn = false;
        int pings = 0;
        int minimized = 0;
        int closed = 0;

        TestSetup()
        {
            test_texts::loadEnglish();
            registry.add({ .id = "test.switch",
                .actionClass = actions::ActionClass::Temporary,
                .params = { { .name = "on", .type = actions::ParamType::Bool } },
                .run =
                    [this](const actions::Params& params) {
                        switchOn = params.getBool("on");
                        return actions::ActionResult::done(switchOn ? "On." : "Off.");
                    },
                .isOn =
                    [this] {
                        return switchOn;
                    },
                .turnOff =
                    [this] {
                        switchOn = false;
                        return actions::ActionResult::done("Off.");
                    } });
            registry.add({ .id = "test.ping", .run = [this](const actions::Params&) {
                              ++pings;
                              return actions::ActionResult::done("Pinged.");
                          } });
            panel.setAreas({ { .id = "testing",
                                 .pages = { { .id = "switches", .rows = { { .actionId = "test.switch" } } },
                                     { .id = "actions", .rows = { { .actionId = "test.ping" }, { .actionId = "test.missing" } } } } },
                { .id = "developer", .pages = { { .id = "console", .rows = { { .actionId = "test.ping" } } } } } });
            panel.setActions({ .minimize =
                                   [this] {
                                       ++minimized;
                                   },
                .close =
                    [this] {
                        ++closed;
                    } });
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("ToolPanel: opens on the front page, which says nothing is on")
{
    TestSetup setup;

    CHECK(setup.panel.selection().isFrontPage());
    CHECK(setup.panel.helpLine().text() == common::text("panel.idle"));
    CHECK(targetAt("crumb", "CHEATS & TOOLS"));
    CHECK_FALSE(targetAt(ROW, "frontPage.resetAll"));
    CHECK_FALSE(targetAt(ROW, "test.switch"));
}

TEST_CASE("ToolPanel: an area opens its first page, and a page row its page")
{
    TestSetup setup;

    CHECK(pressTarget(setup.panel, "area", "testing"));
    CHECK(setup.panel.selection() == ui::Selection{ .area = 0, .page = 0 });
    CHECK(targetAt(ROW, "test.switch"));

    CHECK(pressTarget(setup.panel, "page", "testing.actions"));
    CHECK(setup.panel.selection() == ui::Selection{ .area = 0, .page = 1 });
    CHECK(targetAt(ROW, "test.ping"));
    // a row whose action is not registered is left out
    CHECK_FALSE(targetAt(ROW, "test.missing"));
}

TEST_CASE("ToolPanel: a section's heading comes before its first row")
{
    TestSetup setup;
    setup.panel.setAreas({ { .id = "testing",
        .pages = { { .id = "plain", .rows = { { .actionId = "test.ping" }, { .actionId = "test.switch" } } },
            { .id = "sections", .rows = { { .actionId = "test.ping", .section = "first" }, { .actionId = "test.switch", .section = "second" } } } } } });
    const auto gap = [&](const std::size_t page) {
        setup.panel.openPage(0, page);
        drawFrames(setup.panel, 2);
        const auto ping = targetAt(ROW, "test.ping");
        const auto toggle = targetAt(ROW, "test.switch");
        REQUIRE(ping);
        REQUIRE(toggle);
        return toggle->y - ping->y;
    };

    const float plain = gap(0);
    const float sections = gap(1);

    CHECK(sections > plain + 1.0f);
}

namespace
{
    /**
     * The test's areas with a page of folding sections: "first" with the switch, open at first, and "second" with the
     * ping, folded at first.
     */
    void setFoldingPage(ui::ToolPanel& panel)
    {
        panel.setAreas({ { .id = "testing",
                             .pages = { { .id = "folding",
                                            .rows = { { .actionId = "test.switch", .section = "first" }, { .actionId = "test.ping", .section = "second" } },
                                            .foldingSections = true,
                                            .openAtFirst = { "first" } },
                                 { .id = "other" } } },
            { .id = "developer", .pages = { { .id = "console" } } } });
        panel.openPage(0, 0);
        drawFrames(panel, 2);
    }
}

TEST_CASE("ToolPanel: a page of folding sections opens those it names, a heading's press opens or folds its section")
{
    TestSetup setup;
    setFoldingPage(setup.panel);

    CHECK(targetAt(ROW, "section:first"));
    CHECK(targetAt(ROW, "section:second"));
    CHECK(targetAt(ROW, "test.switch"));
    CHECK_FALSE(targetAt(ROW, "test.ping"));

    pressTarget(setup.panel, ROW, "section:second");
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, "test.ping"));

    pressTarget(setup.panel, ROW, "section:first");
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, "test.switch"));
    CHECK(targetAt(ROW, "test.ping"));
}

TEST_CASE("ToolPanel: a folding section stays as left while another page is shown")
{
    TestSetup setup;
    setFoldingPage(setup.panel);
    pressTarget(setup.panel, ROW, "section:second");

    setup.panel.openPage(0, 1);
    drawFrames(setup.panel, 2);
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(targetAt(ROW, "test.ping"));
}

TEST_CASE("ToolPanel: a search shows the rows it found in a folded section, and the fold stays as it was")
{
    TestSetup setup;
    setFoldingPage(setup.panel);

    setup.panel.setSearchQuery("ping");
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, "test.ping"));

    setup.panel.setSearchQuery("");
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, "test.ping"));
}

TEST_CASE("ToolPanel: an action row its check refuses is disabled, a press does not run it, and the help line says why")
{
    TestSetup setup;
    setup.registry.add({ .id = "test.blockedRun",
        .actionClass = actions::ActionClass::Persistent,
        .run =
            [](const actions::Params&) {
                FAIL("a disabled row ran");
                return actions::ActionResult::done("Done.");
            },
        .check =
            [](const actions::Params&) {
                return std::string("Not now: no game is loaded.");
            } });
    setup.panel.setAreas({ { .id = "testing", .pages = { { .id = "blocked", .rows = { { .actionId = "test.blockedRun" } } }, { .id = "other" } } } });
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    pressTarget(setup.panel, ROW, "test.blockedRun");
    pointAt(setup.panel, ROW, "test.blockedRun");

    CHECK(setup.panel.helpLine().text().find("Not now: no game is loaded.") != std::string::npos);
}

TEST_CASE("ToolPanel: a switch its check refuses is disabled, a press does not run it, and the help line says why")
{
    TestSetup setup;
    setup.registry.add({ .id = "test.blocked",
        .actionClass = actions::ActionClass::Temporary,
        .params = { { .name = "on", .type = actions::ParamType::Bool } },
        .run =
            [](const actions::Params&) {
                FAIL("a disabled switch ran");
                return actions::ActionResult::done("On.");
            },
        .check =
            [](const actions::Params&) {
                return std::string("Not available: the hook did not hold.");
            },
        .isOn =
            [] {
                return false;
            },
        .turnOff =
            [] {
                return actions::ActionResult::done("Off.");
            } });
    setup.panel.setAreas({ { .id = "testing", .pages = { { .id = "blocked", .rows = { { .actionId = "test.blocked" } } }, { .id = "other" } } } });
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    pressTarget(setup.panel, ROW, "test.blocked");
    pointAt(setup.panel, ROW, "test.blocked");

    CHECK(setup.panel.helpLine().text().find("Not available: the hook did not hold.") != std::string::npos);
}

TEST_CASE("ToolPanel: an action row runs its action, and the help line tells its result")
{
    TestSetup setup;
    setup.panel.openPage(1, 0);
    drawFrames(setup.panel, 2);

    CHECK(pressTarget(setup.panel, ROW, "test.ping"));
    pointAt(setup.panel, ROW, "test.ping");

    CHECK(setup.pings == 1);
    CHECK(setup.panel.helpLine().text().find("Pinged.") != std::string::npos);
}

TEST_CASE("ToolPanel: a switch turned on is listed on the front page, and Turn off turns it off")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(pressTarget(setup.panel, ROW, "test.switch"));
    CHECK(setup.switchOn);

    CHECK(pressTarget(setup.panel, "crumb", "CHEATS & TOOLS"));
    CHECK(setup.panel.selection().isFrontPage());
    REQUIRE(targetAt(ROW, "test.switch"));

    CHECK(pressTarget(setup.panel, ROW, "test.switch"));
    CHECK_FALSE(setup.switchOn);
    CHECK(setup.tracker.onActions().empty());
}

TEST_CASE("ToolPanel: an override on is listed by what it holds, and Release releases it")
{
    TestSetup setup;
    bool held = false;
    setup.registry.add({ .id = "test.hold",
        .actionClass = actions::ActionClass::Temporary,
        .params = { { .name = "on", .type = actions::ParamType::Bool } },
        .run =
            [&held](const actions::Params& params) {
                held = params.getBool("on");
                return actions::ActionResult::done(held ? "Held." : "Released.");
            },
        .isOn =
            [&held] {
                return held;
            },
        .turnOff =
            [&held] {
                held = false;
                return actions::ActionResult::done("Released.");
            },
        .onName =
            [] {
                return std::string("Weather held: CommonwealthRadstorm");
            },
        .isOverride = true });
    setup.registry.run("test.hold", { { "on", true } });
    setup.registry.run("test.switch", { { "on", true } });
    drawFrames(setup.panel, 2);

    pointAt(setup.panel, ROW, "test.hold");
    const auto hold = setup.panel.helpLine().text();
    CHECK(hold.find("Weather held: CommonwealthRadstorm") != std::string::npos);
    CHECK(hold.find(common::text("frontPage.releaseHelp")) != std::string::npos);

    pointAt(setup.panel, ROW, "test.switch");
    const auto cheat = setup.panel.helpLine().text();
    CHECK(cheat.find("Weather held") == std::string::npos);
    CHECK(cheat.find(common::text("frontPage.turnOffHelp")) != std::string::npos);

    CHECK(pressTarget(setup.panel, ROW, "test.hold"));
    CHECK_FALSE(held);
    CHECK(setup.switchOn);
}

TEST_CASE("ToolPanel: Reset all turns off what is on")
{
    TestSetup setup;
    setup.registry.run("test.switch", { { "on", true } });
    drawFrames(setup.panel, 2);

    setup.panel.resetAll();
    drawFrames(setup.panel, 2);

    CHECK_FALSE(setup.switchOn);
    CHECK(setup.panel.helpLine().text().find(common::formatText("frontPage.resetDone", 1)) != std::string::npos);
}

TEST_CASE("ToolPanel: Back steps to the area's first page, then the front page, then asks to close")
{
    TestSetup setup;
    setup.panel.openPage(0, 1);

    CHECK(setup.panel.back());
    CHECK(setup.panel.selection() == ui::Selection{ .area = 0, .page = 0 });
    CHECK(setup.panel.back());
    CHECK(setup.panel.selection().isFrontPage());
    CHECK_FALSE(setup.panel.back());
}

TEST_CASE("ToolPanel: Minimize and Close call the host's after the frame")
{
    TestSetup setup;

    CHECK(pressTarget(setup.panel, "titleButton", "Minimize"));
    CHECK(setup.minimized == 1);
    CHECK(pressTarget(setup.panel, "titleButton", "Close"));
    CHECK(setup.closed == 1);
}

TEST_CASE("ToolPanel: Settings shows only where the host opens them, and calls the host's after the frame")
{
    TestSetup setup;
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt("titleButton", "Settings"));

    int settings = 0;
    setup.panel.setActions({ .openSettings = [&settings] {
        ++settings;
    } });
    drawFrames(setup.panel, 2);
    CHECK(pressTarget(setup.panel, "titleButton", "Settings"));
    CHECK(settings == 1);
}

TEST_CASE("ToolPanel: the search keeps the pages with a match, and the open page its rows that match")
{
    TestSetup setup;
    // the strings have no names for the test's actions: a row's name is its key
    setup.panel.setSearchQuery("ping");
    drawFrames(setup.panel, 2);

    CHECK(targetAt("page", "testing.actions"));
    CHECK_FALSE(targetAt("page", "testing.switches"));
    CHECK(targetAt("area", "developer"));

    CHECK(pressTarget(setup.panel, "page", "testing.actions"));
    CHECK(targetAt(ROW, "test.ping"));
    CHECK(targetAt("crumb", "$page.testing.actions"));
}

TEST_CASE("ToolPanel: a page found by the search shows only its rows that match")
{
    TestSetup setup;
    setup.panel.setAreas({ { .id = "testing", .pages = { { .id = "both", .rows = { { .actionId = "test.switch" }, { .actionId = "test.ping" } } }, { .id = "other" } } } });
    setup.panel.openPage(0, 0);
    setup.panel.setSearchQuery("switch");
    drawFrames(setup.panel, 2);

    CHECK(targetAt(ROW, "test.switch"));
    CHECK_FALSE(targetAt(ROW, "test.ping"));
}

TEST_CASE("ToolPanel: Back empties the search first, and the page is whole again")
{
    TestSetup setup;
    setup.panel.setAreas({ { .id = "testing", .pages = { { .id = "both", .rows = { { .actionId = "test.switch" }, { .actionId = "test.ping" } } }, { .id = "other" } } } });
    setup.panel.openPage(0, 0);
    setup.panel.setSearchQuery("switch");
    drawFrames(setup.panel, 2);

    CHECK(setup.panel.back());
    drawFrames(setup.panel, 2);

    CHECK(setup.panel.selection() == ui::Selection{ .area = 0, .page = 0 });
    CHECK(targetAt(ROW, "test.ping"));
    CHECK(targetAt("page", "testing.other"));
}

TEST_CASE("ToolPanel: a search that matches nothing leaves the area list empty")
{
    TestSetup setup;
    setup.panel.setSearchQuery("nothing here");
    drawFrames(setup.panel, 2);

    CHECK_FALSE(targetAt("area", "testing"));
    CHECK_FALSE(targetAt("area", "developer"));
    CHECK(setup.panel.selection().isFrontPage());
}

namespace
{
    /**
     * A page's view over an index it reads at its first search with a query, as the load order's lists do: how often it
     * was read, and how often the search had started when it was first read.
     */
    struct IndexView : ui::PageView
    {
        const int& starts;
        int reads = 0;
        int startsAtFirstRead = -1;

        explicit IndexView(const int& startCount)
            : starts(startCount)
        {}

        std::optional<ui::PointedRow> draw(float, float) override
        {
            return std::nullopt;
        }

        std::size_t search(const search::SearchQuery& query) override
        {
            if (query.empty()) {
                return 0;
            }
            if (reads++ == 0) {
                startsAtFirstRead = starts;
            }
            return 0;
        }
    };

    /**
     * The panel with one page of an index view, and a listener that counts the search's starts, as the mod's reads what
     * the search finds.
     */
    struct SearchStartSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        int starts = 0;
        std::shared_ptr<IndexView> view = std::make_shared<IndexView>(starts);

        SearchStartSetup()
        {
            test_texts::loadEnglish();
            panel.setAreas({ { .id = "testing", .pages = { { .id = "index", .view = view } } } });
            panel.setSearchStartedListener([this] {
                ++starts;
            });
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("ToolPanel: the search starts at its field's first focus, not as the panel draws, and once a session")
{
    SearchStartSetup setup;
    CHECK(setup.starts == 0);
    CHECK(setup.view->reads == 0);

    test_panel::pressTarget(setup.panel, controls::target::SEARCH, "Field");
    CHECK(setup.starts == 1);
    CHECK(setup.view->reads == 0);

    // focused again in the session: told once
    CHECK(setup.panel.back());
    drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, controls::target::SEARCH, "Field");
    CHECK(setup.starts == 1);

    // a load: told again at the next focus
    CHECK(setup.panel.back());
    drawFrames(setup.panel, 2);
    setup.panel.sessionLoaded();
    drawFrames(setup.panel, 2);
    CHECK(setup.starts == 1);
    test_panel::pressTarget(setup.panel, controls::target::SEARCH, "Field");
    CHECK(setup.starts == 2);
}

TEST_CASE("ToolPanel: a query with no focus before starts the search before the views count it, once")
{
    SearchStartSetup setup;

    setup.panel.setSearchQuery("molerat");
    drawFrames(setup.panel, 2);
    CHECK(setup.starts == 1);
    CHECK(setup.view->startsAtFirstRead == 1);

    setup.panel.setSearchQuery("radroach");
    drawFrames(setup.panel, 2);
    CHECK(setup.starts == 1);
    CHECK(setup.view->reads == 2);
}

TEST_CASE("ToolPanel: a read on a worker that finishes has the views count the search again, with the same query")
{
    SearchStartSetup setup;
    setup.panel.setSearchQuery("molerat");
    drawFrames(setup.panel, 2);
    const auto reads = setup.view->reads;
    drawFrames(setup.panel, 2);
    CHECK(setup.view->reads == reads);

    std::promise<void> release;
    auto released = release.get_future().share();
    f4cf::common::BackgroundRead<int> read([released] {
        return [released] {
            released.wait();
            return 1;
        };
    });
    const auto before = f4cf::common::backgroundReadsFinished();
    CHECK(read.get() == nullptr);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->reads == reads);

    release.set_value();
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (f4cf::common::backgroundReadsFinished() == before && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(f4cf::common::backgroundReadsFinished() > before);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->reads == reads + 1);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->reads == reads + 1);
}

namespace
{
    // the destructive action the confirmation tests ask about; its texts are their keys, which the strings do not have
    constexpr auto REMOVE_ALL = "test.removeAll";
    // a destructive action that does not ask
    constexpr auto REMOVE_NOW = "test.removeNow";

    /**
     * A registry with a destructive action that asks and one that does not, and the panel over them with a page of
     * their rows.
     */
    struct ConfirmSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        int removes = 0;
        int removedNow = 0;

        ConfirmSetup()
        {
            test_texts::loadEnglish();
            registry.add({ .id = REMOVE_ALL, .actionClass = actions::ActionClass::Destructive, .run = [this](const actions::Params&) {
                              ++removes;
                              return actions::ActionResult::done("Removed.");
                          } });
            registry.add({ .id = REMOVE_NOW,
                .actionClass = actions::ActionClass::Destructive,
                .run =
                    [this](const actions::Params& params) {
                        removedNow += params.getBool(actions::CONFIRM_PARAM) ? 1 : 0;
                        return actions::ActionResult::done("Removed now.");
                    },
                .ask = false });
            panel.setAreas({ { .id = "items", .pages = { { .id = "danger", .rows = { { .actionId = REMOVE_ALL }, { .actionId = REMOVE_NOW } } } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * A press on a button of the confirmation by its text's key.
         */
        bool pressButton(const std::string& key)
        {
            return pressTarget(panel, "button", common::text(key));
        }
    };
}

TEST_CASE("ToolPanel: a destructive row opens the confirmation and runs nothing, and Cancel closes it")
{
    ConfirmSetup setup;

    CHECK(pressTarget(setup.panel, ROW, REMOVE_ALL));
    REQUIRE(setup.panel.confirmation());
    CHECK(setup.panel.confirmation()->actionId == REMOVE_ALL);
    CHECK(setup.removes == 0);
    CHECK(targetAt("button", common::text("action.test.removeAll.confirm.verb")));
    CHECK(targetAt("button", common::text("confirm.cancel")));

    CHECK(setup.pressButton("confirm.cancel"));
    CHECK_FALSE(setup.panel.confirmation());
    CHECK(setup.removes == 0);
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt("button", common::text("confirm.cancel")));
}

TEST_CASE("ToolPanel: Back closes the confirmation before anything else")
{
    ConfirmSetup setup;
    pressTarget(setup.panel, ROW, REMOVE_ALL);
    REQUIRE(setup.panel.confirmation());

    CHECK(setup.panel.back());
    CHECK_FALSE(setup.panel.confirmation());
    CHECK_FALSE(setup.panel.selection().isFrontPage());
    CHECK(setup.removes == 0);
}

TEST_CASE("ToolPanel: the confirmation's verb runs the action with confirm")
{
    ConfirmSetup setup;
    pressTarget(setup.panel, ROW, REMOVE_ALL);

    CHECK(setup.pressButton("action.test.removeAll.confirm.verb"));
    CHECK_FALSE(setup.panel.confirmation());
    CHECK(setup.removes == 1);
    REQUIRE(setup.panel.lastResult());
    CHECK(setup.panel.lastResult()->result.message == "Removed.");
}

TEST_CASE("ToolPanel: the confirmation names what the run picks where its action makes its texts, else has its strings'")
{
    ConfirmSetup setup;
    setup.registry.add({ .id = "test.setStage",
        .actionClass = actions::ActionClass::Destructive,
        .params = { { .name = "stage", .type = actions::ParamType::Int } },
        .run =
            [](const actions::Params&) {
                return actions::ActionResult::done("Set.");
            },
        .confirmTexts =
            [](const actions::Params& params) {
                return actions::ConfirmTexts{ .title = std::format("Set stage {}?", params.getInt("stage")), .text = "It runs its scripts." };
            } });

    setup.panel.runRow("test.setStage", { { "stage", 40 } }, {});
    REQUIRE(setup.panel.confirmation());
    CHECK(setup.panel.confirmation()->title == "Set stage 40?");
    CHECK(setup.panel.confirmation()->text == "It runs its scripts.");

    setup.panel.back();
    drawFrames(setup.panel, 2);
    pressTarget(setup.panel, ROW, REMOVE_ALL);
    REQUIRE(setup.panel.confirmation());
    CHECK(setup.panel.confirmation()->title == common::text("action.test.removeAll.confirm.title"));
}

TEST_CASE("ToolPanel: a destructive row that does not ask runs at once, confirmed, and opens no confirmation")
{
    ConfirmSetup setup;

    pressTarget(setup.panel, ROW, REMOVE_NOW);
    CHECK_FALSE(setup.panel.confirmation());
    CHECK(setup.removedNow == 1);
    REQUIRE(setup.panel.lastResult());
    CHECK(setup.panel.lastResult()->result.message == "Removed now.");
}

namespace
{
    /**
     * A page of a value row over a value the test holds, a whole number from 0 to 100 while it reads one, an action row
     * with amounts, a value row over three choices worth 1 to 3, and one over round stops whose value is off them; each
     * run recorded.
     */
    struct ValueSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::optional<int> value = 20;
        bool enabled = true;
        std::vector<actions::ParamValues> runs;

        ValueSetup()
        {
            test_texts::loadEnglish();
            registry.add({ .id = "test.value",
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "value", .type = actions::ParamType::Int } },
                .run =
                    [this](const actions::Params& params) {
                        runs.push_back(params.values());
                        value = params.getInt("value");
                        return actions::ActionResult::done("Set.");
                    },
                .readValue = [this]() -> std::optional<actions::ValueSpec> {
                    if (!value) {
                        return std::nullopt;
                    }
                    return actions::ValueSpec{ .value = static_cast<float>(*value), .min = 0.0f, .max = 100.0f, .detail = "20 of 100.", .enabled = enabled };
                } });
            registry.add({ .id = "test.amount",
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "count", .type = actions::ParamType::Int } },
                .run = [this](const actions::Params& params) {
                    runs.push_back(params.values());
                    return actions::ActionResult::done("Added.");
                } });
            registry.add({ .id = "test.choice",
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "value", .type = actions::ParamType::Int } },
                .run =
                    [this](const actions::Params& params) {
                        runs.push_back(params.values());
                        return actions::ActionResult::done("Set.");
                    },
                .readValue = []() -> std::optional<actions::ValueSpec> {
                    return actions::ValueSpec{ .value = 1.0f, .min = 1.0f, .max = 3.0f, .choices = { "First", "Second", "Third" } };
                } });
            registry.add({ .id = "test.stops",
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "value", .type = actions::ParamType::Float } },
                .run =
                    [this](const actions::Params& params) {
                        runs.push_back(params.values());
                        return actions::ActionResult::done("Set.");
                    },
                .readValue = []() -> std::optional<actions::ValueSpec> {
                    return actions::ValueSpec{ .value = 1000.0f, .min = 1.0f, .max = 1000.0f, .stops = { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f } };
                } });
            panel.setAreas({ { .id = "testing",
                .pages = { { .id = "values",
                    .rows = { { .actionId = "test.value" },
                        { .actionId = "test.amount", .stops = { 5, 10, 50 } },
                        { .actionId = "test.choice" },
                        { .actionId = "test.stops" } } } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * A press in a row's control: `fromValueBox` pixels left of its value's box, which is the middle of a
         * slider's track at half the track's width, and the button of an action row with amounts at half the box's.
         */
        void pressControl(const std::string_view key, const float fromValueBox)
        {
            for (const auto& target : controls::targets().targets()) {
                if (target.kind == ROW && target.key == key) {
                    const controls::SliderLayout layout;
                    const float slot = ui::look().controlHeight + ui::look().space2;
                    const ImVec2 at(target.rect.Max.x - slot - layout.valueWidth - fromValueBox, target.rect.GetCenter().y);
                    for (const bool pressed : { false, false, true, false, false }) {
                        test_panel::drawFrame(panel, at, pressed);
                    }
                    return;
                }
            }
            FAIL("no row " << key);
        }
    };
}

TEST_CASE("ToolPanel: a value row shows the game's value, and a press on its track runs its action with a whole number")
{
    ValueSetup setup;
    REQUIRE(targetAt(ROW, "test.value"));

    const controls::SliderLayout layout;
    setup.pressControl("test.value", (controls::CONTROL_COLUMN_WIDTH - layout.valueWidth) * 0.5f);

    REQUIRE(setup.runs.size() == 1);
    const auto set = std::get<int>(setup.runs[0].at("value"));
    CHECK(set > 30);
    CHECK(set < 70);
    // a change that is done tells nothing: the row shows it
    pointAt(setup.panel, ROW, "test.value");
    CHECK(setup.panel.helpLine().text().find("Set.") == std::string::npos);
    CHECK(setup.panel.helpLine().text().find("20 of 100.") != std::string::npos);
}

TEST_CASE("ToolPanel: a value row with no value to read is disabled")
{
    ValueSetup setup;
    setup.value.reset();
    drawFrames(setup.panel, 2);

    const controls::SliderLayout layout;
    setup.pressControl("test.value", (controls::CONTROL_COLUMN_WIDTH - layout.valueWidth) * 0.5f);

    CHECK(setup.runs.empty());
}

TEST_CASE("ToolPanel: an action row with amounts runs its action with the amount picked")
{
    ValueSetup setup;

    setup.pressControl("test.amount", -controls::SliderLayout{}.valueWidth * 0.5f);

    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0] == actions::ParamValues{ { "count", 5 } });
}

TEST_CASE("ToolPanel: a value row with choices is a stepper, a press on its label running its action with the next choice's value")
{
    ValueSetup setup;

    setup.pressControl("test.choice", controls::CONTROL_COLUMN_WIDTH + 100.0f);

    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0] == actions::ParamValues{ { "value", 2 } });
}

TEST_CASE("ToolPanel: a value row with stops is a slider over them, a value off them at the nearest, and runs its action with a stop")
{
    ValueSetup setup;

    const controls::SliderLayout layout;
    setup.pressControl("test.stops", (controls::CONTROL_COLUMN_WIDTH - layout.valueWidth) * 0.5f);

    REQUIRE(setup.runs.size() == 1);
    CHECK(common::fEqual(std::get<float>(setup.runs[0].at("value")), 5.0f));
}

TEST_CASE("ToolPanel: a value row whose spec is not enabled shows its value and changes nothing")
{
    ValueSetup setup;
    setup.enabled = false;
    drawFrames(setup.panel, 2);

    const controls::SliderLayout layout;
    setup.pressControl("test.value", (controls::CONTROL_COLUMN_WIDTH - layout.valueWidth) * 0.5f);

    CHECK(setup.runs.empty());
}

TEST_CASE("ToolPanel: a row's star keeps its action with the amount picked, and pressed again removes it")
{
    TestSetup setup;
    std::vector<favorites::Favorite> kept;
    favorites::FavoritesStore store{ [&kept] {
                                        return favorites::FavoritesRead{ .favorites = kept };
                                    },
        favorites::ReadOn::Caller };
    setup.registry.add({ .id = favorites::ADD_FAVORITE,
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "action", .type = actions::ParamType::String },
            { .name = "params", .type = actions::ParamType::String },
            { .name = "name", .type = actions::ParamType::String },
            { .name = "kept", .type = actions::ParamType::String, .defaultValue = actions::Value(std::string()) } },
        .run =
            [&kept, &store](const actions::Params& params) {
                kept.push_back({ .action = params.getString("action"), .name = params.getString("params") });
                store.written(kept);
                return actions::ActionResult::done("Kept in Favorites: Ping.");
            },
        .favorite = false });
    setup.registry.add({ .id = favorites::REMOVE_FAVORITE,
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "favorite", .type = actions::ParamType::Int } },
        .run =
            [&kept, &store](const actions::Params& params) {
                kept.erase(kept.begin() + (params.getInt("favorite") - 1));
                store.written(kept);
                return actions::ActionResult::done("Ping is no longer a favorite.");
            },
        .favorite = false });
    ui::FavoriteStars stars{ setup.registry, [&store] {
                                return &store;
                            } };
    ui::setFavoriteStars(&stars);
    setup.panel.openPage(0, 1);
    drawFrames(setup.panel, 2);

    CHECK(pressTarget(setup.panel, ui::STAR_TARGET, "test.ping"));
    REQUIRE(kept.size() == 1);
    CHECK(kept[0].action == "test.ping");
    CHECK(kept[0].name == "{}");
    CHECK(setup.pings == 0);
    CHECK(setup.panel.helpLine().text().find("Kept in Favorites: Ping.") != std::string::npos);

    pressTarget(setup.panel, ui::STAR_TARGET, "test.ping");
    CHECK(kept.empty());

    // a switch's star keeps the switch, which it does not flip
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    pressTarget(setup.panel, ui::STAR_TARGET, "test.switch");
    REQUIRE(kept.size() == 1);
    CHECK(kept[0].action == "test.switch");
    CHECK_FALSE(setup.switchOn);
    ui::setFavoriteStars(nullptr);
}

TEST_CASE("ToolPanel: the front page's Recent, the last runs, each run again by its action's own button")
{
    TestSetup setup;
    std::vector<int> added;
    setup.registry.add({ .id = "test.add",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "count", .type = actions::ParamType::Int, .defaultValue = actions::Value(1) } },
        .run =
            [&added](const actions::Params& params) {
                added.push_back(params.getInt("count"));
                return actions::ActionResult::done("Added " + std::to_string(params.getInt("count")) + ".");
            },
        .describe =
            [](const actions::Params&) {
                return std::string("Stimpak");
            } });
    CHECK_FALSE(targetAt(ROW, "frontPage.recent.0"));

    setup.registry.run("test.add", { { "count", 25 } });
    setup.registry.run("test.add", { { "count", 5 } });
    // a switch turned on is not listed
    setup.registry.run("test.switch", { { "on", true } });
    drawFrames(setup.panel, 2);
    REQUIRE(targetAt(ROW, "frontPage.recent.0"));
    REQUIRE(targetAt(ROW, "frontPage.recent.1"));
    CHECK_FALSE(targetAt(ROW, "frontPage.recent.2"));
    pointAt(setup.panel, ROW, "frontPage.recent.1");
    CHECK(setup.panel.helpLine().text().find("Stimpak") != std::string::npos);
    CHECK(setup.panel.helpLine().text().find("Added 25.") != std::string::npos);

    // pressed on its button, in the value's place before the slot
    const auto pressButton = [&setup](const std::string_view key) {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                const controls::SliderLayout layout;
                const ImVec2 at(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y);
                for (const bool pressed : { false, false, true, false, false }) {
                    test_panel::drawFrame(setup.panel, at, pressed);
                }
                return;
            }
        }
    };
    pressButton("frontPage.recent.1");
    CHECK(added == std::vector<int>{ 25, 5, 25 });
    REQUIRE(setup.tracker.recent().size() == 2);
    CHECK(std::get<int>(setup.tracker.recent()[0].params.at("count")) == 25);

    // its row stays under the ray, though it is the latest now
    pressButton("frontPage.recent.1");
    CHECK(added == std::vector<int>{ 25, 5, 25, 25 });

    // the end of the session forgets them
    setup.tracker.clear();
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, "frontPage.recent.0"));
}

TEST_CASE("ToolPanel: runValue tells nothing of a done change, and keeps one refused, its handler given each")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    bool refuse = false;
    registry.add({ .id = "test.level",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "value", .type = actions::ParamType::Int } },
        .run = [&refuse](const actions::Params&) {
            return refuse ? actions::ActionResult::refused("Not set.") : actions::ActionResult::done("Set.");
        } });
    std::vector<actions::ResultStatus> given;
    const auto handler = [&given](const actions::ActionResult& result) {
        given.push_back(result.status);
    };

    panel.runValue("test.level", { { "value", 5 } }, handler);
    CHECK_FALSE(panel.lastResult());

    refuse = true;
    panel.runValue("test.level", { { "value", 6 } }, handler);
    REQUIRE(panel.lastResult());
    CHECK(panel.lastResult()->result.message == "Not set.");
    CHECK(given == std::vector{ actions::ResultStatus::Done, actions::ResultStatus::Refused });
}

TEST_CASE("ToolPanel: the texts loaded in another language have every page's view take its texts again, once")
{
    // a view that counts the changes of language it is told of
    struct CountingView : ui::PageView
    {
        int changes = 0;

        std::optional<ui::PointedRow> draw(float, float) override
        {
            return std::nullopt;
        }

        void textsChanged() override
        {
            ++changes;
        }
    };

    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    const auto shown = std::make_shared<CountingView>();
    const auto hidden = std::make_shared<CountingView>();
    panel.setAreas({ { .id = "testing", .pages = { { .id = "shown", .view = shown }, { .id = "hidden", .view = hidden } } } });
    test_texts::loadEnglish();
    drawFrames(panel, 2);
    const int atFirst = shown->changes;

    const auto folder = std::filesystem::temp_directory_path() / "CheatsToolsFO4Tests" / "panelLanguage";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    test_texts::copyEnglishTo(folder);
    std::ofstream(folder / std::format("{}_de.txt", Version::PROJECT), std::ios::binary) << "$panel.close\tSchliessen\r\n";
    strings::loadTexts("de", folder);
    drawFrames(panel, 2);

    CHECK(shown->changes == atFirst + 1);
    CHECK(hidden->changes == atFirst + 1);
    test_texts::loadEnglish();
}

namespace
{
    /**
     * A stand-in view, of a page or of a page under it: a row it draws, its target `key`, and how often it was shown.
     */
    struct StandInView : ui::PageView
    {
        std::string key;
        int shownCount = 0;

        explicit StandInView(std::string targetKey)
            : key(std::move(targetKey))
        {}

        std::optional<ui::PointedRow> draw(const float width, float) override
        {
            const auto pos = ImGui::GetCursorScreenPos();
            const float height = ui::look().controlHeight;
            ImGui::Dummy(ImVec2(width, height));
            controls::targets().add(controls::target::ROW, key, ImRect(pos, ImVec2(pos.x + width, pos.y + height)));
            return ImGui::IsItemHovered() ? std::optional(ui::PointedRow{ .text = key, .help = key + " help" }) : std::nullopt;
        }

        void shown(bool) override
        {
            ++shownCount;
        }
    };

    /**
     * World » Quests as a stand-in page, with a stand-in page to open under it, and Developer » Console.
     */
    struct ChildSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::shared_ptr<StandInView> page = std::make_shared<StandInView>("list");
        std::shared_ptr<StandInView> child = std::make_shared<StandInView>("quest");

        ChildSetup()
        {
            test_texts::loadEnglish();
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "quests", .view = page } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 1);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("ToolPanel: a page opens a page under it, none on the front page, and Back goes back to the page as it was left")
{
    ChildSetup setup;
    CHECK(setup.page->shownCount == 1);

    CHECK(setup.panel.openChild(setup.child, "The Molecular Level"));
    drawFrames(setup.panel, 2);
    CHECK(setup.panel.selection().child);
    REQUIRE(setup.panel.child());
    CHECK(setup.panel.child()->name == "The Molecular Level");
    CHECK(setup.child->shownCount == 1);
    CHECK(targetAt("row", "quest"));
    CHECK_FALSE(targetAt("row", "list"));
    pointAt(setup.panel, "row", "quest");
    CHECK(setup.panel.helpLine().text().find("quest help") != std::string::npos);

    CHECK(setup.panel.back());
    drawFrames(setup.panel, 2);
    CHECK_FALSE(setup.panel.selection().child);
    CHECK_FALSE(setup.panel.child());
    CHECK(targetAt("row", "list"));
    CHECK(setup.page->shownCount == 1);

    setup.panel.openFrontPage();
    CHECK_FALSE(setup.panel.openChild(setup.child, "The Molecular Level"));
}

TEST_CASE("ToolPanel: Back from a page under a page keeps the search's query, which the next Back clears")
{
    ChildSetup setup;
    setup.panel.setSearchQuery("quests");
    drawFrames(setup.panel, 2);
    setup.panel.openChild(setup.child, "The Molecular Level");
    drawFrames(setup.panel, 2);

    CHECK(setup.panel.back());
    CHECK_FALSE(setup.panel.selection().child);
    CHECK(setup.panel.searchQuery() == "quests");
    CHECK(setup.panel.back());
    CHECK(setup.panel.searchQuery().empty());
}

TEST_CASE("ToolPanel: the page's row in the area list goes back to it from the page under it, and another page drops it")
{
    ChildSetup setup;
    setup.panel.openChild(setup.child, "The Molecular Level");
    drawFrames(setup.panel, 2);

    CHECK(pressTarget(setup.panel, "page", "world.quests"));
    CHECK_FALSE(setup.panel.selection().child);
    CHECK(setup.page->shownCount == 1);

    setup.panel.openChild(setup.child, "The Molecular Level");
    drawFrames(setup.panel, 2);
    CHECK(pressTarget(setup.panel, "page", "world.time"));
    CHECK_FALSE(setup.panel.selection().child);
    CHECK_FALSE(setup.panel.child());

    setup.panel.openPage(0, 1);
    setup.panel.openChild(setup.child, "The Molecular Level");
    setup.panel.reset();
    CHECK(setup.panel.selection().isFrontPage());
    CHECK_FALSE(setup.panel.child());
}

TEST_CASE("ToolPanel: a page opened from a page under a page is under that one, Back goes through each, and the page's crumb past all")
{
    ChildSetup setup;
    const auto inner = std::make_shared<StandInView>("inner");
    setup.panel.openChild(setup.child, "Outer");
    drawFrames(setup.panel, 2);
    setup.panel.openChild(inner, "Inner");
    drawFrames(setup.panel, 2);
    REQUIRE(setup.panel.child());
    CHECK(setup.panel.child()->name == "Inner");
    CHECK(targetAt("row", "inner"));

    CHECK(setup.panel.back());
    drawFrames(setup.panel, 2);
    REQUIRE(setup.panel.child());
    CHECK(setup.panel.child()->name == "Outer");
    CHECK(setup.panel.selection().child);
    CHECK(targetAt("row", "quest"));
    CHECK(setup.child->shownCount == 1);

    setup.panel.openChild(inner, "Inner");
    drawFrames(setup.panel, 2);
    CHECK(pressTarget(setup.panel, "page", "world.quests"));
    CHECK_FALSE(setup.panel.child());
    CHECK_FALSE(setup.panel.selection().child);

    // a view open already is shown again, not opened twice
    setup.panel.openChild(setup.child, "Outer");
    setup.panel.openChild(setup.child, "Outer");
    CHECK(setup.panel.back());
    CHECK_FALSE(setup.panel.child());
}

TEST_CASE("ToolPanel: an action a page's view holds says on the front page where it lives, as a row's does")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    bool held = false;
    registry.add({ .id = "test.hold",
        .actionClass = actions::ActionClass::Temporary,
        .params = { { .name = "on", .type = actions::ParamType::Bool } },
        .run =
            [&held](const actions::Params& params) {
                held = params.getBool("on");
                return actions::ActionResult::done(held ? "Held." : "Released.");
            },
        .isOn =
            [&held] {
                return held;
            },
        .turnOff =
            [&held] {
                held = false;
                return actions::ActionResult::done("Released.");
            },
        .isOverride = true });
    const auto weather = std::make_shared<StandInView>("weathers");
    panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "weather", .view = weather, .viewActions = { "test.hold" } } } } });
    registry.run("test.hold", { { "on", true } });
    drawFrames(panel, 2);

    pointAt(panel, ROW, "test.hold");
    CHECK(panel.helpLine().text().find(
              common::formatText("frontPage.onHelp", common::text("area.world"), common::text("page.world.weather"), common::text("frontPage.releaseHelp"))) != std::string::npos);
}

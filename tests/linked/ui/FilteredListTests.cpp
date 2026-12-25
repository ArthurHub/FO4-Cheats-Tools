#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "TestPanel.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

using namespace cheats_tools;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view OPTION = "option";
    constexpr auto FROM_KEY = "items.from";
    constexpr auto SWITCH_KEY = "items.option.obtainableOnly";

    /**
     * A fruit of a source, 1 or 2.
     */
    struct Fruit
    {
        std::string name;
        std::size_t source = 0;
    };

    /**
     * A page of fruits under a filtered list with the item browser's texts: From (All, First, Second), a switch under
     * Options, and a row of its own where asked. It counts each time its rows are taken, and keeps what the list gave it.
     */
    class FruitsView : public ui::PageView
    {
    public:
        std::vector<Fruit> fruits{ { "Apple", 1 }, { "Avocado", 1 }, { "Banana", 2 } };
        bool read = true;
        std::uint32_t revision = 1;
        std::size_t source = 0;
        bool option = false;
        bool ownRow = false;
        int refreshes = 0;
        std::vector<bool> optionSets;
        std::vector<std::string> listed;
        ui::FilteredList browser{ { .filters = "items.filters",
            .options = "items.options",
            .section = "items.section",
            .notReadYet = "items.notReadYet",
            .nothingHere = "items.nothingHere",
            .nothingMatches = "items.nothingMatches",
            .matchesElsewhere = "items.matchesElsewhere" } };

        std::optional<ui::PointedRow> draw(const float width, const float height) override
        {
            return browser.draw(width,
                height,
                { .id = "FruitRows",
                    .index = read ? this : nullptr,
                    .revision = revision,
                    .refresh =
                        [&] {
                            ++refreshes;
                            listed = found(source, browser.query());
                            std::vector<ui::ListSection> sections;
                            if (!listed.empty()) {
                                sections.push_back({ .id = "fruits", .name = "Fruits", .count = listed.size(), .rows = listed.size() });
                            }
                            browser.list().setSections(std::move(sections), ui::Headings::Plain);
                        },
                    .countEverywhere =
                        [&] {
                            return found(0, browser.query()).size();
                        },
                    .lead =
                        [&] {
                            return lead();
                        },
                    .drawRow = [&](std::size_t, const std::size_t row, const float rowWidth) -> std::optional<ui::PointedRow> {
                        ui::drawMutedText(listed[row], rowWidth);
                        return std::nullopt;
                    } });
        }

        std::size_t search(const search::SearchQuery& query) override
        {
            return browser.search(query, [&] {
                ++counts;
                return found(0, query).size();
            });
        }

        void shown(const bool searching) override
        {
            if (searching) {
                source = 0;
            }
            browser.markStale();
        }

        // how many times the search counted the rows of every source
        int counts = 0;

    private:
        /**
         * The fruits of a source, 0 for both, that a query finds.
         */
        std::vector<std::string> found(const std::size_t of, const search::SearchQuery& query) const
        {
            std::vector<std::string> names;
            for (const auto& fruit : fruits) {
                if ((of == 0 || fruit.source == of) && (query.empty() || !search::matchRanges(query, fruit.name).empty())) {
                    names.push_back(fruit.name);
                }
            }
            return names;
        }

        ui::FilterLead lead()
        {
            ui::FilterLead lead{ .heading = "Fruits of " + std::to_string(source), .listed = listed.size() };
            lead.choices.push_back({ .key = FROM_KEY,
                .names = { "All", "First", "Second" },
                .chosen = source,
                .counts = { "3", "2", "1" },
                .ruleAfter = 0,
                .help = "Where the fruits are from.",
                .pick = [this](const std::size_t picked) {
                    source = picked;
                } });
            if (ownRow) {
                lead.ownRows.emplace_back([](const ImVec2& pos) -> std::optional<ui::PointedRow> {
                    ImGui::SetCursorScreenPos(pos);
                    std::size_t stop = 0;
                    const auto drawn = ui::drawActionRow(pos,
                        { .key = "fruits.own",
                            .label = "Own row",
                            .buttonText =
                                [](int) {
                                    return std::string("Go");
                                } },
                        stop);
                    return drawn.hovered ? std::optional(ui::PointedRow{ .text = "Own row", .help = "The view's own." }) : std::nullopt;
                });
            }
            lead.options.push_back({ .key = SWITCH_KEY, .on = option, .set = [this](const bool on) {
                                        optionSets.push_back(on);
                                        option = on;
                                    } });
            return lead;
        }
    };

    /**
     * The panel with the fruits' page only, shown and drawn.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::shared_ptr<FruitsView> view = std::make_shared<FruitsView>();

        explicit TestSetup(const bool read = true, const bool ownRow = false)
        {
            test_texts::loadEnglish();
            view->read = read;
            view->ownRow = ownRow;
            panel.setAreas({ { .id = "items", .pages = { { .id = "browser", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }
    };

    /**
     * A target's top as the last frame drew it.
     */
    float topOf(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                return target.rect.Min.y;
            }
        }
        FAIL("no row " << key);
        return 0.0f;
    }
}

TEST_CASE("FilteredList: before its index is read it takes no rows and draws no filters")
{
    TestSetup setup(false);

    CHECK(setup.view->refreshes == 0);
    CHECK_FALSE(targetAt(ROW, "items.filters"));

    setup.view->read = true;
    drawFrames(setup.panel, 2);

    CHECK(setup.view->refreshes == 1);
    CHECK(targetAt(ROW, "items.filters"));
}

TEST_CASE("FilteredList: its rows are taken as it is first drawn, and again only as the list is stale or its index's revision changes")
{
    TestSetup setup;
    REQUIRE(setup.view->refreshes == 1);
    CHECK(setup.view->listed == std::vector<std::string>{ "Apple", "Avocado", "Banana" });

    drawFrames(setup.panel, 3);
    CHECK(setup.view->refreshes == 1);

    setup.view->revision = 2;
    drawFrames(setup.panel, 2);
    CHECK(setup.view->refreshes == 2);

    setup.view->browser.markStale();
    drawFrames(setup.panel, 2);
    CHECK(setup.view->refreshes == 3);
}

TEST_CASE("FilteredList: a pick in a choice gives the view the option's place, and the rows are taken again in the same frame")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, FROM_KEY);
    drawFrames(setup.panel, 2);
    REQUIRE(targetAt(OPTION, "Second"));
    pressTarget(setup.panel, OPTION, "Second");

    CHECK(setup.view->source == 2);
    CHECK(setup.view->listed == std::vector<std::string>{ "Banana" });
}

TEST_CASE("FilteredList: a press on the filters' heading folds the choices and Options away, and another opens them")
{
    TestSetup setup;
    REQUIRE(targetAt(ROW, FROM_KEY));
    REQUIRE(targetAt(ROW, "items.options"));

    pressTarget(setup.panel, ROW, "items.filters");
    drawFrames(setup.panel, 2);

    CHECK(setup.view->browser.filtersFolded());
    CHECK_FALSE(targetAt(ROW, FROM_KEY));
    CHECK_FALSE(targetAt(ROW, "items.options"));
    CHECK(setup.view->refreshes == 1);

    pressTarget(setup.panel, ROW, "items.filters");
    drawFrames(setup.panel, 2);

    CHECK(targetAt(ROW, FROM_KEY));
}

TEST_CASE("FilteredList: Options is folded at first, and a press on a switch under it gives the view its new state and takes the rows again")
{
    TestSetup setup;
    REQUIRE(setup.view->browser.optionsFolded());
    CHECK_FALSE(targetAt(ROW, SWITCH_KEY));

    pressTarget(setup.panel, ROW, "items.options");
    drawFrames(setup.panel, 2);
    REQUIRE(targetAt(ROW, SWITCH_KEY));
    pressTarget(setup.panel, ROW, SWITCH_KEY);

    CHECK(setup.view->optionSets == std::vector<bool>{ true });
    CHECK(setup.view->refreshes == 2);
}

TEST_CASE("FilteredList: the view's own row stands under the choices, and Options a row under it")
{
    // one panel at a time: a second ImGui context beside the first is not drawn
    float optionsTop = 0.0f;
    {
        TestSetup without;
        optionsTop = topOf("items.options") - topOf(FROM_KEY);
    }

    TestSetup with(true, true);
    REQUIRE(targetAt(ROW, "fruits.own"));

    CHECK(common::fEqual(topOf("fruits.own") - topOf(FROM_KEY), optionsTop));
    CHECK(common::fEqual(topOf("items.options") - topOf(FROM_KEY), optionsTop * 2.0f));
}

TEST_CASE("FilteredList: the help line tells the filters' heading, a choice, and the option the ray is on in its open list")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "items.filters");
    CHECK(setup.panel.helpLine().text() == "Fruits of 0: " + common::text("items.filters.help"));

    pointAt(setup.panel, ROW, FROM_KEY);
    CHECK(setup.panel.helpLine().text() == common::text(FROM_KEY) + ": Where the fruits are from.");

    pressTarget(setup.panel, ROW, FROM_KEY);
    drawFrames(setup.panel, 2);
    pointAt(setup.panel, OPTION, "Second");
    CHECK(setup.panel.helpLine().text() == common::text(FROM_KEY) + ": Second");
}

TEST_CASE("FilteredList: the panel's search counts the rows of every filter, and none without a query")
{
    TestSetup setup;
    setup.view->source = 2;
    setup.view->browser.markStale();
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("ban");
    drawFrames(setup.panel, 2);

    // the search counts the fruits of both sources, and the list keeps its filter
    CHECK(setup.view->counts > 0);
    CHECK(setup.view->listed == std::vector<std::string>{ "Banana" });
    CHECK(setup.view->browser.matchesElsewhere() == 0);

    const int counted = setup.view->counts;
    setup.panel.setSearchQuery("");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->counts == counted);
}

TEST_CASE("FilteredList: with nothing under the filters chosen, it counts what the search finds with every filter at All")
{
    TestSetup setup;
    setup.view->source = 2;
    setup.view->browser.markStale();
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("avo");
    drawFrames(setup.panel, 2);

    CHECK(setup.view->listed.empty());
    CHECK(setup.view->browser.matchesElsewhere() == 1);

    // with no query an empty list is only empty
    setup.view->fruits = { { "Apple", 1 } };
    setup.panel.setSearchQuery("");
    setup.view->browser.markStale();
    drawFrames(setup.panel, 2);

    CHECK(setup.view->listed.empty());
    CHECK(setup.view->browser.matchesElsewhere() == 0);
}

TEST_CASE("FilteredList: a choice by place lists the places given, the chosen one's option chosen, and a pick gives its place")
{
    const std::vector<std::size_t> places{ 0, 2, 5 };
    const std::vector<std::string> names{ "All", "one", "two", "three", "four", "five" };
    const std::vector<std::string> counts{ "9", "0", "4", "0", "0", "5" };
    std::size_t picked = 0;

    const auto choice = ui::placedChoice("items.from", 5, { .places = places, .names = names, .counts = counts, .ruleAfter = 2 }, "Help.", [&](const std::size_t place) {
        picked = place;
    });

    CHECK(choice.names == std::vector<std::string_view>{ "All", "two", "five" });
    CHECK(choice.counts == std::vector<std::string_view>{ "9", "4", "5" });
    CHECK(choice.leads.empty());
    CHECK(choice.chosen == 2);
    CHECK(choice.ruleAfter == 1);
    choice.pick(1);
    CHECK(picked == 2);

    // a chosen place the list does not show is no option
    CHECK(ui::placedChoice("items.from", 3, { .places = places, .names = names, .counts = counts }, "", nullptr).chosen == 3);
}

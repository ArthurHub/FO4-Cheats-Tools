#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/changes/ChangesActions.h"
#include "areas/developer/changes/ChangesView.h"

using namespace cheats_tools;
using areas::developer::changes::ChangeLine;
using cheats_tools::changes::ChangeSection;
using test_panel::drawFrames;
using test_panel::targetAt;

namespace
{
    /**
     * The panel with Developer » What changed only, over a mark and lines the test sets; each run is kept.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::string marked;
        std::optional<std::vector<ChangeLine>> lines;
        std::uint32_t revision = 0;
        std::vector<std::string> runs;
        std::function<void()> onRun;
        std::shared_ptr<areas::developer::changes::ChangesView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::developer::changes::ChangesView>(areas::developer::changes::ChangesHost{ .markedAt =
                                                                                                                        [this] {
                                                                                                                            return marked;
                                                                                                                        },
                .lines = [this]() -> const auto& {
                    return lines;
                },
                .revision =
                    [this] {
                        return revision;
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues&, const ui::RowResultHandler&) {
                        runs.push_back(actionId);
                        if (onRun) {
                            onRun();
                        }
                    } });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "changes", .view = view } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("ChangesView: Compare waits for a mark")
{
    TestSetup setup;
    test_panel::pressTarget(setup.panel, "row", areas::developer::changes::COMPARE);
    CHECK(setup.runs.empty());
    test_panel::pressTarget(setup.panel, "row", areas::developer::changes::MARK);
    setup.marked = "at 13:45";
    drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, "row", areas::developer::changes::COMPARE);
    CHECK(setup.runs == std::vector<std::string>{ areas::developer::changes::MARK, areas::developer::changes::COMPARE });
}

TEST_CASE("ChangesView: a Compare that finds fewer changes shows those in the frame it is pressed in")
{
    TestSetup setup;
    setup.marked = "at 13:45";
    setup.lines.emplace();
    for (int item = 0; item < 8; ++item) {
        setup.lines->push_back({ .section = ChangeSection::Items, .name = "Item " + std::to_string(item), .before = "2", .now = "3" });
    }
    ++setup.revision;
    drawFrames(setup.panel, 3);
    REQUIRE(targetAt("row", "section:items"));
    setup.onRun = [&setup] {
        // a list of its own, so a row drawn by the last Compare's places reads past its end
        setup.lines = std::vector<ChangeLine>{ { .section = ChangeSection::Globals, .name = "MyModStarted", .before = "0", .now = "1" } };
        ++setup.revision;
    };
    test_panel::pressTarget(setup.panel, "row", areas::developer::changes::COMPARE);
    CHECK(targetAt("row", "section:globals"));
    CHECK_FALSE(targetAt("row", "section:items"));
}

TEST_CASE("ChangesView: the changes in the sections that have any, by themselves folded, and a search narrows them")
{
    TestSetup setup;
    setup.marked = "at 13:45";
    setup.lines = { { .section = ChangeSection::Items, .name = "Stimpak", .before = "2", .now = "3" },
        { .section = ChangeSection::Globals, .name = "MyModStarted", .before = "0", .now = "1" },
        { .section = ChangeSection::ByItself, .name = "GameHour", .before = "13.7", .now = "13.9" } };
    ++setup.revision;
    drawFrames(setup.panel, 3);
    CHECK(targetAt("row", "section:items"));
    CHECK(targetAt("row", "section:globals"));
    CHECK(targetAt("row", "section:byItself"));
    CHECK_FALSE(targetAt("row", "section:you"));

    const auto height = [&] {
        return targetAt("row", "section:byItself")->y;
    };
    const auto before = height();
    test_panel::pressTarget(setup.panel, "row", "section:items");
    CHECK(height() < before);

    CHECK(setup.view->search(search::SearchQuery("mymod")) == 1);
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt("row", "section:items"));
    CHECK(targetAt("row", "section:globals"));
}

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/sounds/SoundActions.h"
#include "areas/playback/PlaybackView.h"

using namespace cheats_tools;
using cheats_tools::records::ListedRecord;
using test_panel::drawFrames;
using test_panel::targetAt;

namespace
{
    /**
     * The panel with Developer » Sounds only, over the sounds of two plugins, the first with conditions as an idle may
     * have; each run is kept.
     */
    struct TestSetup
    {
        struct Run
        {
            std::string action;
            actions::ParamValues params;
        };

        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        records::RecordIndex index{ { "Fallout4.esm", "Mine.esp" },
            { { .formId = 0x1234, .plugin = 0, .localId = 0x1234, .editorId = "AMBRadioLP" }, { .formId = 0x02000801, .plugin = 1, .localId = 0x801, .editorId = "MySound" } } };
        std::uint32_t playing = 0;
        std::string whyNot;
        std::vector<Run> runs;
        std::vector<std::string> opened;
        std::shared_ptr<areas::playback::PlaybackView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::playback::PlaybackView>(areas::developer::sounds::soundsPage(),
                areas::playback::PlaybackHost{ .index =
                                                   [this] {
                                                       return &index;
                                                   },
                    .playing =
                        [this] {
                            return playing;
                        },
                    .whyNotStop =
                        [this] {
                            return playing ? std::string() : std::string("Nothing plays.");
                        },
                    .whyNot =
                        [this](const bool atTarget) {
                            return atTarget ? whyNot : std::string();
                        },
                    .help =
                        [](const ListedRecord& listed, const std::string&) {
                            return listed.editorId;
                        },
                    .hasConditions =
                        [](const ListedRecord& listed) {
                            return listed.plugin == 0;
                        },
                    .openConditions =
                        [this](const ListedRecord& listed) {
                            opened.push_back(listed.editorId);
                        },
                    .run =
                        [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler&) {
                            runs.push_back({ actionId, params });
                        } });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "sounds", .view = view } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 3);
        }

        /**
         * A press on a row's own button, at its right.
         */
        void press(const std::string& key)
        {
            for (const auto& target : ui::controls::targets().targets()) {
                if (target.kind == "row" && target.key == key) {
                    const ImVec2 at(target.rect.Max.x - 80.0f, target.rect.GetCenter().y);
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

TEST_CASE("PlaybackView: a row plays its own, and its conditions open from it")
{
    TestSetup setup;
    setup.press("Mine.esp:0x801");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::developer::sounds::PLAY_SOUND);
    CHECK(std::get<actions::FormRef>(setup.runs[0].params.at("sound")) == actions::FormRef{ .plugin = "Mine.esp", .localId = 0x801 });
    CHECK_FALSE(std::get<bool>(setup.runs[0].params.at("atTarget")));
    test_panel::pressTarget(setup.panel, "button", "Fallout4.esm:0x1234/Conditions");
    CHECK(setup.opened == std::vector<std::string>{ "AMBRadioLP" });
    CHECK_FALSE(targetAt("button", "Mine.esp:0x801/Conditions"));
}

TEST_CASE("PlaybackView: Stop waits for something that plays")
{
    TestSetup setup;
    test_panel::pressTarget(setup.panel, "row", areas::developer::sounds::STOP_SOUND);
    CHECK(setup.runs.empty());
    setup.playing = 0x1234;
    drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, "row", areas::developer::sounds::STOP_SOUND);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::developer::sounds::STOP_SOUND);
}

TEST_CASE("PlaybackView: From narrows the list, and a search opens it in every plugin")
{
    TestSetup setup;
    setup.view->setSource(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == std::vector<std::size_t>{ 1 });
    CHECK(setup.view->search(search::SearchQuery("ambradio")) == 1);
    setup.view->shown(true);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == std::vector<std::size_t>{ 0 });
}

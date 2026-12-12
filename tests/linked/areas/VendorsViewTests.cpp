#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/actors/CompanionActions.h"
#include "areas/actors/VendorsView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::actors::VendorLine;
using areas::actors::VendorList;
using areas::actors::VendorsView;
using test_panel::drawFrames;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view BUTTON = "button";

    const actions::FormRef ARTURO{ .plugin = "Fallout4.esm", .localId = 0x2CB9 };
    const actions::FormRef MYRNA{ .plugin = "Fallout4.esm", .localId = 0x2CC0 };
    const actions::FormRef DAISY{ .plugin = "Fallout4.esm", .localId = 0x22953 };
    const actions::FormRef CRICKET{ .plugin = "Fallout4.esm", .localId = 0x12FCD0 };

    std::string rowKey(const actions::FormRef& actor)
    {
        return "vendor:" + actor.plugin + ":" + std::format("{:#x}", actor.localId);
    }

    /**
     * The panel with Actors » Vendors only: Arturo in memory, Myrna far with a place, Daisy far with none, Cricket in
     * Traveling. The host records each run with its params.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        VendorList list{ .vendors = { { .name = "Arturo Rodriguez", .section = "Diamond City", .sells = "Weapons", .actor = ARTURO, .inMemory = true, .hasPlace = true },
                             { .name = "Myrna", .section = "Diamond City", .sells = "General goods", .actor = MYRNA, .hasPlace = true },
                             { .name = "Daisy", .section = "Goodneighbor", .sells = "General goods", .actor = DAISY },
                             { .name = "Cricket", .section = "Traveling", .sells = "Weapons", .actor = CRICKET, .hasPlace = true } } };
        std::vector<std::pair<std::string, actions::ParamValues>> runs;
        int reloads = 0;
        std::shared_ptr<VendorsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<VendorsView>(areas::actors::VendorsHost{ .vendors =
                                                                                 [this] {
                                                                                     return list;
                                                                                 },
                .reload =
                    [this] {
                        ++reloads;
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        runs.emplace_back(actionId, params);
                        onResult(actions::ActionResult::done(""));
                    } });
            panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" }, { .id = "companions" }, { .id = "vendors", .view = view } } },
                { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 2);
            drawFrames(panel, 2);
        }

        /**
         * A press in the middle of a row's main button, in the value's place before the slot.
         */
        void pressMain(const std::string_view key)
        {
            for (const auto& target : controls::targets().targets()) {
                if (target.kind == ROW && target.key == key) {
                    const controls::SliderLayout layout;
                    const ImVec2 at(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y);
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

TEST_CASE("VendorsView: the vendors by place, the first two sections open at first; the file is read as the page is shown")
{
    TestSetup setup;

    CHECK(setup.reloads == 1);
    CHECK(targetAt(ROW, "section:vendors:Diamond City"));
    CHECK(targetAt(ROW, rowKey(ARTURO)));
    CHECK(targetAt(ROW, "section:vendors:Goodneighbor"));
    CHECK(targetAt(ROW, "section:vendors:Traveling"));
    CHECK_FALSE(targetAt(ROW, rowKey(CRICKET)));

    pressTarget(setup.panel, ROW, "section:vendors:Traveling");
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, rowKey(CRICKET)));
}

TEST_CASE("VendorsView: Go and Bring run with the vendor's reference; a far vendor has Go to its place and no Bring")
{
    TestSetup setup;

    setup.pressMain(rowKey(ARTURO));
    pressTarget(setup.panel, BUTTON, rowKey(ARTURO) + "/" + common::text("action.actor.bring.button"));
    REQUIRE(setup.runs.size() == 2);
    CHECK(setup.runs[0].first == areas::actors::ACTOR_GO_TO);
    CHECK(std::get<actions::FormRef>(setup.runs[0].second.at("actor")) == ARTURO);
    CHECK(setup.runs[1].first == areas::actors::ACTOR_BRING);

    setup.pressMain(rowKey(MYRNA));
    REQUIRE(setup.runs.size() == 3);
    CHECK(std::get<actions::FormRef>(setup.runs[2].second.at("actor")) == MYRNA);
    // Bring is disabled while Myrna is far
    pressTarget(setup.panel, BUTTON, rowKey(MYRNA) + "/" + common::text("action.actor.bring.button"));
    CHECK(setup.runs.size() == 3);
}

TEST_CASE("VendorsView: a far vendor with no place is disabled and runs nothing")
{
    TestSetup setup;

    setup.pressMain(rowKey(DAISY));
    CHECK(setup.runs.empty());
}

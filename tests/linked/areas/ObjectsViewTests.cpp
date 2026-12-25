#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/ReferenceBox.h"
#include "areas/world/Objects.h"
#include "areas/world/ObjectsView.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using cheats_tools::world::ObjectIndex;
using cheats_tools::world::ObjectType;
using test_panel::drawFrame;
using test_panel::drawFrames;
using test_panel::pointAt;

namespace
{
    /**
     * The panel with World » Objects only, over objects of two plugins; each run is kept with what gives its result.
     */
    struct TestSetup
    {
        struct Run
        {
            std::string action;
            actions::ParamValues params;
            ui::RowResultHandler onResult;
        };

        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        ObjectIndex index{ { "Fallout4.esm", "Chairs.esp" },
            { { .formId = 0x0001ED2F, .plugin = 0, .localId = 0x1ED2F, .editorId = "WorkbenchArmorA", .name = "Armor Workbench", .type = ObjectType::Furniture },
                { .formId = 0x02000801, .plugin = 1, .localId = 0x801, .editorId = "ChairOfMine", .type = ObjectType::Furniture },
                { .formId = 0x0001E5F4, .plugin = 0, .localId = 0x1E5F4, .editorId = "RockPileL01", .type = ObjectType::Statics },
                { .formId = 0x0001E5F5, .plugin = 0, .localId = 0x1E5F5, .editorId = "DoorArmory", .type = ObjectType::Doors } } };
        std::shared_ptr<areas::world::ObjectsView> view;
        std::vector<Run> runs;

        TestSetup()
        {
            test_texts::loadEnglish();
            areas::world::registerObjectActions(registry);
            view = std::make_shared<areas::world::ObjectsView>(areas::world::ObjectsHost{ .index =
                                                                                              [this] {
                                                                                                  return &index;
                                                                                              },
                .run =
                    [this](const std::string& action, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        runs.push_back({ action, params, std::move(onResult) });
                    } });
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "objects", .view = view } } } });
            panel.openPage(0, 1);
            drawFrames(panel, 2);
        }

        std::vector<std::pair<std::string, std::vector<std::string>>> shown() const
        {
            std::vector<std::pair<std::string, std::vector<std::string>>> sections;
            for (const auto& [id, places] : view->sections()) {
                std::vector<std::string> names;
                for (const auto place : places) {
                    names.push_back(index.objects()[place].editorId);
                }
                sections.emplace_back(id, std::move(names));
            }
            return sections;
        }
    };

    using Shown = std::vector<std::pair<std::string, std::vector<std::string>>>;
}

TEST_CASE("Objects: the furniture at first, the statics only of a plugin or a search")
{
    TestSetup setup;
    CHECK(setup.shown() == Shown{ { "furniture", { "ChairOfMine", "WorkbenchArmorA" } } });

    setup.view->setType(ObjectType::Statics);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown().empty());

    setup.view->setSource(0);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Shown{ { "statics", { "RockPileL01" } } });

    setup.view->setSource(std::nullopt);
    setup.view->setType(std::nullopt);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Shown{ { "furniture", { "ChairOfMine", "WorkbenchArmorA" } }, { "doors", { "DoorArmory" } } });

    setup.panel.setSearchQuery("rock");
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Shown{ { "statics", { "RockPileL01" } } });
}

TEST_CASE("Objects: Place runs with the object, on its button alone, and the help has its name and plugin")
{
    TestSetup setup;
    pointAt(setup.panel, "row", "Fallout4.esm:0x1ED2F");
    CHECK(std::string(setup.panel.helpLine().text()).find("Armor Workbench, 0001ED2F of Fallout4.esm") != std::string::npos);

    for (const auto& target : ui::controls::targets().targets()) {
        if (target.kind == "row" && target.key == "Fallout4.esm:0x1ED2F") {
            const ImVec2 at(target.rect.Max.x - ui::slotWidth() - 20.0f, target.rect.GetCenter().y);
            for (const bool pressed : { false, false, true, false, false }) {
                drawFrame(setup.panel, at, pressed);
            }
            break;
        }
    }
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::world::PLACE_OBJECT);
    CHECK(setup.runs[0].params == actions::ParamValues{ { areas::world::OBJECT_PARAM, actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x1ED2F } } });
}

TEST_CASE("Objects: the preview's box is turned as the game turns a reference, clockwise from the north")
{
    using Catch::Approx;
    // two wide, four deep and six high, its origin on its floor, facing the east
    const auto box = areas::boxAt(RE::NiPoint3(-1.0f, -2.0f, 0.0f), RE::NiPoint3(1.0f, 4.0f, 6.0f), RE::NiPoint3(100.0f, 200.0f, 10.0f), 1.57079633f);
    CHECK(box.halfSize.x == Approx(1.0f));
    CHECK(box.halfSize.y == Approx(3.0f));
    CHECK(box.halfSize.z == Approx(3.0f));
    // its middle is one ahead of its origin, which is the east
    CHECK(box.transform.translate.x == Approx(101.0f));
    CHECK(box.transform.translate.y == Approx(200.0f));
    CHECK(box.transform.translate.z == Approx(13.0f));
    float most = 0.0f;
    for (const auto& corner : areas::cornersOf(box)) {
        most = (std::max)(most, corner.x);
    }
    CHECK(most == Approx(104.0f));
}

TEST_CASE("Objects: what has no bounds shows as a small cube on the spot")
{
    const auto box = areas::boxAt({}, {}, RE::NiPoint3(0.0f, 0.0f, 10.0f), 0.0f);
    CHECK(box.halfSize.x > 0.0f);
    CHECK(box.transform.translate.z - box.halfSize.z == Catch::Approx(10.0f));
}

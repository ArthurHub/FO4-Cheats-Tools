#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/actors/ActorActions.h"
#include "areas/actors/NpcSpawnView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"

using namespace cheats_tools;
using areas::actors::NpcSpawnView;
using cheats_tools::actors::Disposition;
using cheats_tools::actors::NpcType;
using test_panel::drawFrame;
using test_panel::drawFrames;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * The panel with Actors » Spawn only, over an index of five NPCs of two plugins, two of them sharing a name, and
     * three Common NPCs groups, whose Spawn records what it spawns.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        cheats_tools::actors::NpcIndex index{ { "Fallout4.esm", "MyMod.esp" },
            { { .formId = 0x0001E6D3, .plugin = 0, .localId = 0x1E6D3, .name = "Raider", .type = NpcType::Humans, .leveled = true },
                { .formId = 0x0001E6D4, .plugin = 0, .localId = 0x1E6D4, .name = "Raider", .type = NpcType::Humans },
                { .formId = 0x00002F1E, .plugin = 0, .localId = 0x2F1E, .name = "Piper Wright", .type = NpcType::Humans, .unique = true },
                { .formId = 0x0002C4C1, .plugin = 0, .localId = 0x2C4C1, .name = "Mirelurk", .type = NpcType::Creatures },
                { .formId = 0x01000800, .plugin = 1, .localId = 0x800, .name = "Assaultron", .type = NpcType::Robots } },
            { { .name = "Raiders", .npcs = { { .plugin = "Fallout4.esm", .localId = 0x1E6D3 } } },
                { .name = "Creatures", .npcs = { { .plugin = "Fallout4.esm", .localId = 0x2C4C1 } } },
                { .name = "Robots", .npcs = { { .plugin = "MyMod.esp", .localId = 0x800 } } } } };
        bool loaded = true;
        int reloads = 0;
        std::vector<std::tuple<actions::FormRef, int, Disposition>> spawned;
        std::vector<bool> oneOfEachName;
        std::shared_ptr<NpcSpawnView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<NpcSpawnView>(areas::actors::NpcSpawnHost{ .index = [this]() -> const cheats_tools::actors::NpcIndex* {
                                                                                  return loaded ? &index : nullptr;
                                                                              },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        CHECK(actionId == areas::actors::SPAWN);
                        spawned.emplace_back(std::get<actions::FormRef>(params.at("npc")),
                            std::get<int>(params.at("count")),
                            *cheats_tools::actors::dispositionById(std::get<std::string>(params.at("as"))));
                        onResult(actions::ActionResult::done("Spawned."));
                    },
                .setOneOfEachName =
                    [this](const bool on) {
                        oneOfEachName.push_back(on);
                        index.setOptions({ .oneOfEachName = on });
                    },
                .reloadCommon =
                    [this] {
                        ++reloads;
                    } });
            panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn", .view = view } } }, { .id = "developer", .pages = { { .id = "session" } } } });
        }

        /**
         * The names of the NPCs the list shows.
         */
        std::vector<std::string> shownNames() const
        {
            std::vector<std::string> names;
            for (const auto place : view->shownNpcs()) {
                names.push_back(index.entries()[place].name);
            }
            return names;
        }
    };

    /**
     * The box of a row the last frame drew.
     */
    ImRect rowOf(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                return target.rect;
            }
        }
        FAIL("no row " << key);
        return {};
    }

    /**
     * The middle of the Spawn button of a row the last frame drew: in the slider's value's place, before the slot at
     * the row's right.
     */
    ImVec2 spawnButtonOf(const std::string_view key)
    {
        const auto rect = rowOf(key);
        const controls::SliderLayout layout;
        const float slot = ui::look().controlHeight + ui::look().space2;
        return ImVec2(rect.Max.x - slot - layout.valueWidth * 0.5f, rect.GetCenter().y);
    }

    /**
     * Presses a spot for a frame, between frames that point at it.
     */
    void press(TestSetup& setup, const ImVec2 at)
    {
        for (const bool pressed : { false, false, true, false, false }) {
            drawFrame(setup.panel, at, pressed);
        }
    }
}

TEST_CASE("NpcSpawnView: lists the Common NPCs by their groups at first, with From, Type and Spawn as above them")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(setup.view->source() == 0);
    CHECK(setup.view->sectionNames() == std::vector<std::string>{ "Raiders", "Creatures", "Robots" });
    CHECK(setup.shownNames() == std::vector<std::string>{ "Raider", "Mirelurk", "Assaultron" });
    CHECK(test_panel::targetAt(ROW, "actors.from"));
    CHECK(test_panel::targetAt(ROW, "actors.type"));
    CHECK(test_panel::targetAt(ROW, "actors.spawnAs"));
    CHECK(test_panel::targetAt(ROW, "Fallout4.esm:0x1E6D3"));
}

TEST_CASE("NpcSpawnView: a type narrows the Common NPCs inside their groups")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setType(NpcType::Creatures);
    drawFrames(setup.panel, 2);

    CHECK(setup.view->sectionNames() == std::vector<std::string>{ "Creatures" });
    CHECK(setup.shownNames() == std::vector<std::string>{ "Mirelurk" });
}

TEST_CASE("NpcSpawnView: All plugins and a plugin are by type, one NPC of each name")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("all"));
    drawFrames(setup.panel, 2);

    CHECK(setup.view->sectionNames() == std::vector<std::string>{ "Humans", "Robots", "Creatures" });
    // the list in name order, its sections by type
    CHECK(setup.shownNames() == std::vector<std::string>{ "Assaultron", "Mirelurk", "Piper Wright", "Raider" });

    setup.view->setSource(*setup.index.sourceById("MyMod.esp"));
    drawFrames(setup.panel, 2);
    CHECK(setup.view->sectionNames() == std::vector<std::string>{ "Robots" });
}

TEST_CASE("NpcSpawnView: Options' switch lists every record of a name, for the session through the host")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("all"));
    setup.view->setType(NpcType::Humans);
    drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, ROW, "actors.options");
    drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, ROW, "actors.option.oneOfEachName");
    drawFrames(setup.panel, 2);

    CHECK(setup.oneOfEachName == std::vector<bool>{ false });
    CHECK(setup.shownNames() == std::vector<std::string>{ "Piper Wright", "Raider", "Raider" });
}

TEST_CASE("NpcSpawnView: a press on Spawn spawns 1 as default at first, a unique NPC too")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("all"));
    drawFrames(setup.panel, 2);

    press(setup, spawnButtonOf("Fallout4.esm:0x1E6D3"));
    press(setup, spawnButtonOf("Fallout4.esm:0x2F1E"));

    REQUIRE(setup.spawned.size() == 2);
    CHECK(std::get<0>(setup.spawned[0]) == actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x1E6D3 });
    CHECK(std::get<1>(setup.spawned[0]) == 1);
    CHECK(std::get<2>(setup.spawned[0]) == Disposition::Default);
    CHECK(std::get<0>(setup.spawned[1]) == actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x2F1E });
    CHECK(std::get<1>(setup.spawned[1]) == 1);
}

TEST_CASE("NpcSpawnView: Spawn as steps to Foe on a press, and the rows spawn as foes")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    const auto spawnAs = rowOf("actors.spawnAs");
    press(setup, ImVec2(spawnAs.Min.x + 20.0f, spawnAs.GetCenter().y));
    CHECK(setup.view->disposition() == Disposition::Foe);
    // the list stays as it is: Spawn as is no filter
    CHECK(setup.shownNames() == std::vector<std::string>{ "Raider", "Mirelurk", "Assaultron" });

    press(setup, spawnButtonOf("Fallout4.esm:0x1E6D3"));
    REQUIRE(setup.spawned.size() == 1);
    CHECK(std::get<2>(setup.spawned[0]) == Disposition::Foe);
}

TEST_CASE("NpcSpawnView: the panel's search counts the NPCs of every plugin, and opening the page shows them from All plugins of every type")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setType(NpcType::Creatures);
    drawFrames(setup.panel, 2);
    const auto reloads = setup.reloads;

    setup.panel.setSearchQuery("raider");
    setup.panel.openFrontPage();
    drawFrames(setup.panel, 1);
    REQUIRE(test_panel::pressTarget(setup.panel, "area", "actors"));
    drawFrames(setup.panel, 2);

    CHECK(setup.view->source() == *setup.index.sourceById("all"));
    CHECK(setup.shownNames() == std::vector<std::string>{ "Raider" });
    // the Common NPCs file is read again as the page is shown
    CHECK(setup.reloads > reloads);
}

TEST_CASE("NpcSpawnView: searched while it is shown, its filters stay, and the empty list counts the NPCs of every plugin and type")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setType(NpcType::Creatures);
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("raider");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->source() == 0);
    CHECK(setup.shownNames().empty());
    CHECK(setup.view->matchesElsewhere() == 1);
}

TEST_CASE("NpcSpawnView: before the game's data is loaded, it lists nothing")
{
    TestSetup setup;
    setup.loaded = false;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(setup.view->shownNpcs().empty());
    CHECK_FALSE(test_panel::targetAt(ROW, "actors.from"));
}

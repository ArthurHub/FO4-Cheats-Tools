#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/effects/EffectActions.h"
#include "areas/effects/EffectsView.h"

using namespace cheats_tools;
using areas::effects::EffectsView;
using cheats_tools::effects::ActiveEffect;
using cheats_tools::effects::SpellHold;
using cheats_tools::effects::SpellKind;
using cheats_tools::records::ListedRecord;
using test_panel::drawFrames;
using test_panel::pointAt;

namespace
{
    constexpr auto ROW = "row";

    /**
     * The panel with Player » Effects only, over two effects and the spells of two plugins; each run is kept.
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
            { { .formId = 0x0002C5F8, .plugin = 0, .localId = 0x2C5F8, .editorId = "abSpeedBonus", .name = "Speed" },
                { .formId = 0x0004F6DB, .plugin = 0, .localId = 0x4F6DB, .editorId = "RadsPoison" },
                { .formId = 0x02000801, .plugin = 1, .localId = 0x801, .editorId = "abMyBonus" } } };
        std::vector<ActiveEffect> effects{
            { .number = 7, .formId = 0x1234, .name = "Slow Time", .sourceId = 0x58AA6, .sourceName = "Jet", .sourcePlugin = "Fallout4.esm", .secondsLeft = 9.0f },
            { .number = 9, .formId = 0x5678, .name = "Fortify Strength", .magnitude = 2.0f, .hasConditions = true }
        };
        std::uint32_t actor = 0x14;
        std::map<std::string, SpellHold> holds{ { "abSpeedBonus", SpellHold::Own }, { "RadsPoison", SpellHold::Record } };
        std::vector<Run> runs;
        std::vector<int> opened;
        std::shared_ptr<EffectsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<EffectsView>(areas::effects::EffectsHost{ .endEffect = "player.endEffect",
                .setSpell = "player.setSpell",
                .castSpell = "player.castSpell",
                .index =
                    [this] {
                        return &index;
                    },
                .kindOf =
                    [](const ListedRecord& listed) {
                        return listed.editorId.starts_with("ab") ? SpellKind::Ability : SpellKind::Spell;
                    },
                .actor =
                    [this] {
                        return actor;
                    },
                .whyNoActor =
                    [] {
                        return std::string("Pick a target first.");
                    },
                .effects =
                    [this] {
                        return actor ? effects : std::vector<ActiveEffect>{};
                    },
                .holdOf = [this](const ListedRecord& listed) -> std::optional<SpellHold> {
                    if (!actor) {
                        return std::nullopt;
                    }
                    const auto found = holds.find(listed.editorId);
                    return found == holds.end() ? SpellHold::None : found->second;
                },
                .castable =
                    [](const ListedRecord& listed) {
                        return listed.editorId != "RadsPoison";
                    },
                .openConditions =
                    [this](const ActiveEffect& effect) {
                        opened.push_back(effect.number);
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler&) {
                        runs.push_back({ actionId, params });
                    } });
            panel.setAreas({ { .id = "player", .pages = { { .id = "effects", .view = view } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 3);
        }

        std::string helpAt(const std::string& key)
        {
            pointAt(panel, ROW, key);
            return panel.helpLine().text();
        }

        /**
         * A press on the row's own button, at its right.
         */
        void press(const std::string& key)
        {
            for (const auto& target : ui::controls::targets().targets()) {
                if (target.kind == ROW && target.key == key) {
                    const ImVec2 at(target.rect.Max.x - 80.0f, target.rect.GetCenter().y);
                    for (const bool pressed : { false, false, true, false, false }) {
                        test_panel::drawFrame(panel, at, pressed);
                    }
                    return;
                }
            }
            FAIL("no row " << key);
        }

        bool lists(const std::string& key) const
        {
            return test_panel::targetAt(ROW, key).has_value();
        }
    };
}

TEST_CASE("EffectsView: the effects active now, each ended by its number, one with conditions opening them")
{
    TestSetup setup;
    CHECK(setup.view->listed() == 2);
    CHECK(setup.helpAt("effect:7-00058AA6-0").find("Jet") != std::string::npos);
    setup.press("effect:7-00058AA6-0");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == "player.endEffect");
    CHECK(std::get<std::string>(setup.runs[0].params.at(areas::effects::EFFECT_PARAM)) == "7-00058AA6-0");
    CHECK_FALSE(test_panel::targetAt("button", "effect:7-00058AA6-0/Conditions"));
    test_panel::pressTarget(setup.panel, "button", "effect:9-00000000-0/Conditions");
    CHECK(setup.opened == std::vector<int>{ 9 });
    CHECK(setup.runs.size() == 1);
}

TEST_CASE("EffectsView: the effects held off are listed apart, those of one ability each a row of its own")
{
    TestSetup setup;
    setup.effects.push_back({ .formId = 0x249F69, .name = "Reduce", .sourceId = 0x249F6A, .inactive = true });
    setup.effects.push_back({ .formId = 0x249F69, .name = "Reduce", .sourceId = 0x249F6A, .place = 1, .inactive = true });
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 2);
    setup.view->setShow(EffectsView::Show::HeldOff);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 2);
    CHECK(setup.lists("effect:0-00249F6A-0"));
    CHECK(setup.lists("effect:0-00249F6A-1"));
    CHECK_FALSE(setup.lists("effect:7-00058AA6-0"));
}

TEST_CASE("EffectsView: an effect that ended leaves the list at the next read")
{
    TestSetup setup;
    setup.effects.pop_back();
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 1);
    CHECK_FALSE(setup.lists("effect:9-00000000-0"));
}

TEST_CASE("EffectsView: the actor's own spells are taken away, its record's are not, and the others given")
{
    TestSetup setup;
    setup.view->setShow(EffectsView::Show::Its);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 2);
    setup.press("spell:Fallout4.esm:0x2C5F8");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == "player.setSpell");
    CHECK(std::get<int>(setup.runs[0].params.at(actions::VALUE_PARAM)) == 0);
    CHECK(setup.helpAt("spell:Fallout4.esm:0x4F6DB").find(common::text("effects.spell.record")) != std::string::npos);

    setup.view->setShow(EffectsView::Show::All);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 3);
    setup.press("spell:Mine.esp:0x801");
    REQUIRE(setup.runs.size() == 2);
    CHECK(std::get<int>(setup.runs[1].params.at(actions::VALUE_PARAM)) == 1);
    test_panel::pressTarget(setup.panel, "button", "spell:Mine.esp:0x801/Cast");
    REQUIRE(setup.runs.size() == 3);
    CHECK(setup.runs[2].action == "player.castSpell");
}

TEST_CASE("EffectsView: From and Type narrow the spells, and a search shows every one it finds")
{
    TestSetup setup;
    setup.view->setShow(EffectsView::Show::All);
    setup.view->setKind(SpellKind::Ability);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 2);
    setup.view->setSource(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 1);
    CHECK(setup.view->search(search::SearchQuery("rads")) == 1);
    setup.view->shown(true);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 1);
    CHECK(setup.lists("spell:Fallout4.esm:0x4F6DB"));
}

TEST_CASE("EffectsView: with no actor it says so, and a spell's row why it does nothing")
{
    TestSetup setup;
    setup.actor = 0;
    drawFrames(setup.panel, 2);
    CHECK(setup.view->listed() == 0);
    setup.view->setShow(EffectsView::Show::All);
    drawFrames(setup.panel, 2);
    CHECK(setup.helpAt("spell:Mine.esp:0x801").find("Pick a target first.") != std::string::npos);
}

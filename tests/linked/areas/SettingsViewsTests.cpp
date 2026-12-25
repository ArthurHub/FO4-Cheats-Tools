#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/ActorValueEdits.h"
#include "areas/ValuesView.h"
#include "areas/developer/settings/GameValues.h"
#include "areas/developer/settings/SettingsView.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using namespace cheats_tools::areas::developer::settings;
using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;
using cheats_tools::settings::Setting;
using cheats_tools::settings::SettingIndex;
using cheats_tools::settings::SettingKind;
using cheats_tools::settings::SettingSource;
using cheats_tools::settings::SettingValue;
using test_panel::drawFrame;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr auto TIME_SCALE = "Fallout4.esm:0x3A";
    constexpr auto DEBUG_ON = "Mod.esp:0x801";

    /**
     * The panel with Developer » Globals and Game settings over values of the test's own, which a run changes as the
     * game's actions do.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        RecordIndex globals{ { "Fallout4.esm", "Mod.esp" },
            { { .formId = 0x3A, .plugin = 0, .localId = 0x3A, .editorId = "TimeScale" },
                { .formId = 0x07000801, .plugin = 1, .localId = 0x801, .editorId = "Mod_DebugOn" },
                { .formId = 0x07000802, .plugin = 1, .localId = 0x802, .editorId = "Mod_Version", .constant = true } } };
        std::map<std::string, float> globalValues{ { "TimeScale", 20.0f }, { "Mod_DebugOn", 0.0f }, { "Mod_Version", 1.5f } };
        std::map<std::string, float> globalStarts;
        SettingIndex settings{ { { .name = "fJumpHeightMin" },
            { .name = "iMaxCrimeDistance", .kind = SettingKind::Whole },
            { .name = "sYes", .kind = SettingKind::Text },
            { .name = "bAllowMe", .kind = SettingKind::Switch },
            { .name = "rColor", .kind = SettingKind::Color },
            { .name = "fDefaultWorldFOV:Display", .source = SettingSource::Ini } } };
        std::map<std::string, SettingValue> settingValues{ { "fJumpHeightMin", 90.0f },
            { "iMaxCrimeDistance", std::int32_t{ 5 } },
            { "sYes", std::string("Yes") },
            { "bAllowMe", false },
            { "rColor", std::string("255, 128, 0") },
            { "fDefaultWorldFOV:Display", 80.0f } };
        std::map<std::string, SettingValue> settingStarts;
        std::shared_ptr<areas::ValuesView> globalsView;
        std::shared_ptr<SettingsView> settingsView;
        std::vector<std::pair<std::string, actions::ParamValues>> runs;
        actions::ActionResult result = actions::ActionResult::done("");

        TestSetup()
        {
            test_texts::loadEnglish();
            registerValueActions(registry, tracker.settings());
            const auto run = [this](const std::string& action, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                runs.emplace_back(action, params);
                onResult(result);
            };
            globalsView = std::make_shared<areas::ValuesView>(globalsPage(),
                areas::ValuesHost{ .index =
                                       [this] {
                                           return &globals;
                                       },
                    .value =
                        [this](const ListedRecord& global) {
                            return globalValues.at(global.editorId);
                        },
                    .start =
                        [this](const ListedRecord& global) {
                            const auto found = globalStarts.find(global.editorId);
                            return found == globalStarts.end() ? std::nullopt : std::optional(found->second);
                        },
                    .help = globalHelp,
                    .run = run });
            settingsView = std::make_shared<SettingsView>(SettingsHost{ .index =
                                                                            [this] {
                                                                                return &settings;
                                                                            },
                .value =
                    [this](const Setting& setting) {
                        return settingValues.at(setting.name);
                    },
                .start =
                    [this](const Setting& setting) {
                        const auto found = settingStarts.find(setting.name);
                        return found == settingStarts.end() ? std::nullopt : std::optional(found->second);
                    },
                .run = run });
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" } } },
                { .id = "developer", .pages = { { .id = "globals", .view = globalsView }, { .id = "settings", .view = settingsView } } } });
            panel.openPage(1, 0);
            drawFrames(panel, 2);
        }

        std::vector<std::string> shownGlobals() const
        {
            std::vector<std::string> names;
            for (const auto place : globalsView->listed()) {
                names.push_back(globals.records()[place].editorId);
            }
            return names;
        }

        std::vector<std::string> shownSettings() const
        {
            std::vector<std::string> names;
            for (const auto& [id, places] : settingsView->sections()) {
                for (const auto place : places) {
                    names.push_back(id + ":" + settings.settings()[place].name);
                }
            }
            return names;
        }

        std::string help() const
        {
            return std::string(panel.helpLine().text());
        }
    };

    /**
     * A press on a row's value, at the right of its control column, before the slot: a slider's box, a text, or On.
     */
    void pressValue(ui::ToolPanel& panel, const std::string_view key)
    {
        for (const auto& target : ui::controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                const ImVec2 at(target.rect.Max.x - ui::slotWidth() - 30.0f, target.rect.GetCenter().y);
                for (const bool pressed : { false, false, true, false, false }) {
                    drawFrame(panel, at, pressed);
                }
                return;
            }
        }
        FAIL("no row " << key);
    }

    /**
     * A text typed in the field that is edited, over its text, and Enter.
     */
    void type(ui::ToolPanel& panel, const char* text)
    {
        ImGui::GetIO().AddInputCharactersUTF8(text);
        drawFrames(panel, 2);
        for (const bool down : { true, false }) {
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, down);
            drawFrames(panel, 1);
        }
        drawFrames(panel, 1);
    }

    const actions::FormRef TIME_SCALE_FORM{ .plugin = "Fallout4.esm", .localId = 0x3A };
    const actions::FormRef DEBUG_ON_FORM{ .plugin = "Mod.esp", .localId = 0x801 };
}

TEST_CASE("Globals: every global by editor ID, narrowed by From, Show and the search")
{
    TestSetup setup;
    CHECK(setup.shownGlobals() == std::vector<std::string>{ "Mod_DebugOn", "Mod_Version", "TimeScale" });

    setup.globalsView->setSource(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownGlobals() == std::vector<std::string>{ "Mod_DebugOn", "Mod_Version" });
    setup.globalsView->setShown(areas::ValuesShown::NotZero);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownGlobals() == std::vector<std::string>{ "Mod_Version" });
    setup.globalsView->setSource(std::nullopt);
    setup.globalsView->setShown(areas::ValuesShown::Switches);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownGlobals() == std::vector<std::string>{ "Mod_DebugOn" });

    setup.globalStarts["TimeScale"] = 16.0f;
    setup.globalsView->setShown(areas::ValuesShown::Changed);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownGlobals() == std::vector<std::string>{ "TimeScale" });

    setup.globalsView->setShown(areas::ValuesShown::All);
    setup.panel.setSearchQuery("debug");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownGlobals() == std::vector<std::string>{ "Mod_DebugOn" });
}

TEST_CASE("Globals: a typed value sets the global, past the slider's range and with decimals, and a switch flips it")
{
    TestSetup setup;
    pressValue(setup.panel, TIME_SCALE);
    type(setup.panel, "1234.5");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0] == std::pair<std::string, actions::ParamValues>{ SET_GLOBAL, { { "global", TIME_SCALE_FORM }, { "value", 1234.5f } } });

    setup.globalsView->setShown(areas::ValuesShown::Switches);
    drawFrames(setup.panel, 2);
    pressValue(setup.panel, DEBUG_ON);
    REQUIRE(setup.runs.size() == 2);
    CHECK(setup.runs[1] == std::pair<std::string, actions::ParamValues>{ SET_GLOBAL, { { "global", DEBUG_ON_FORM }, { "value", 1.0f } } });
}

TEST_CASE("Globals: Reset is on a changed row only, and puts it back; the help line has the value from before")
{
    TestSetup setup;
    CHECK_FALSE(targetAt(ui::RESET_TARGET, TIME_SCALE));

    setup.globalStarts["TimeScale"] = 16.0f;
    drawFrames(setup.panel, 1);
    pointAt(setup.panel, ROW, TIME_SCALE);
    CHECK(setup.help().find("Form ID 0000003A of Fallout4.esm. The save keeps a change. (It was 16)") != std::string::npos);
    pointAt(setup.panel, ui::RESET_TARGET, TIME_SCALE);
    CHECK(setup.help().find("Reset: Puts TimeScale back to 16.") != std::string::npos);
    pressTarget(setup.panel, ui::RESET_TARGET, TIME_SCALE);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0] == std::pair<std::string, actions::ParamValues>{ RESET_GLOBAL, { { "global", TIME_SCALE_FORM } } });

    pointAt(setup.panel, ROW, "Mod.esp:0x802");
    CHECK(setup.help().find("a constant") != std::string::npos);
}

TEST_CASE("Actor values: found by the name the game shows too, narrowed to those raised or lowered, set and reset by their form")
{
    const areas::actor_values::Whose whose{ .setAction = "test.setActorValue",
        .resetAction = "test.resetActorValue",
        .actor =
            [] {
                return RE::NiPointer<RE::Actor>();
            },
        .whyNone =
            [] {
                return std::string("Nobody.");
            } };
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    areas::actor_values::registerActorValueActions(registry, whose);
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const RecordIndex index{ { "Fallout4.esm" },
        { { .formId = 0x2C5, .localId = 0x2C5, .editorId = "Agility", .name = "Agility" },
            { .formId = 0x2D4, .localId = 0x2D4, .editorId = "Health", .name = "Health" },
            { .formId = 0x2E3, .localId = 0x2E3, .editorId = "DamageResist", .name = "Ballistic protection" } } };
    std::vector<std::pair<std::string, actions::ParamValues>> runs;
    const auto view = std::make_shared<areas::ValuesView>(areas::actor_values::actorValuesPage(whose),
        areas::ValuesHost{ .index =
                               [&] {
                                   return &index;
                               },
            .value =
                [](const ListedRecord& listed) {
                    return listed.editorId == "Agility" ? 7.0f : 0.0f;
                },
            .start = [](const ListedRecord& listed) -> std::optional<float> {
                return listed.editorId == "Agility" ? std::optional(3.0f) : std::nullopt;
            },
            .modified =
                [](const ListedRecord& listed) {
                    return listed.editorId == "Health";
                },
            .help =
                [](const ListedRecord&, const std::string&) {
                    return std::string("Help.");
                },
            .run =
                [&](const std::string& action, const actions::ParamValues& params, const ui::RowResultHandler&) {
                    runs.emplace_back(action, params);
                } });
    panel.setAreas({ { .id = "player", .pages = { { .id = "actorValues", .view = view } } } });
    panel.openPage(0, 0);
    drawFrames(panel, 2);
    CHECK(view->listed() == std::vector<std::size_t>{ 0, 1, 2 });

    pressTarget(panel, ui::RESET_TARGET, "Fallout4.esm:0x2C5");
    CHECK(runs == std::vector{ std::pair<std::string, actions::ParamValues>{ "test.resetActorValue",
                      { { "actorValue", actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x2C5 } } } } });

    view->setShown(areas::ValuesShown::Modified);
    drawFrames(panel, 2);
    REQUIRE(view->listed().size() == 1);
    CHECK(index.records()[view->listed()[0]].editorId == "Health");

    view->setShown(areas::ValuesShown::All);
    panel.setSearchQuery("ballistic");
    drawFrames(panel, 2);
    REQUIRE(view->listed().size() == 1);
    CHECK(index.records()[view->listed()[0]].editorId == "DamageResist");

    const auto none = registry.run("test.setActorValue", { { "actorValue", actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x2C5 } }, { "value", 5.0f } });
    CHECK(none.status == actions::ResultStatus::Refused);
    CHECK(none.message == "Nobody.");
}

TEST_CASE("Globals: a refused change stays with its row, a done one tells nothing")
{
    TestSetup setup;
    setup.result = actions::ActionResult::refused("Not set.");
    pressValue(setup.panel, TIME_SCALE);
    type(setup.panel, "5");
    pointAt(setup.panel, ROW, TIME_SCALE);
    CHECK(setup.help().find("Not set.") != std::string::npos);

    setup.result = actions::ActionResult::done("Set.");
    pressValue(setup.panel, TIME_SCALE);
    type(setup.panel, "6");
    pointAt(setup.panel, ROW, TIME_SCALE);
    CHECK(setup.help().find("et.") == std::string::npos);
}

TEST_CASE("Game settings: in a section for each source, narrowed by Source, Type, Show and the search")
{
    TestSetup setup;
    setup.panel.openPage(1, 1);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownSettings() ==
          std::vector<std::string>{ "game:bAllowMe", "game:fJumpHeightMin", "game:iMaxCrimeDistance", "game:rColor", "game:sYes", "ini:fDefaultWorldFOV:Display" });

    setup.settingsView->setKind(SettingKind::Decimal);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownSettings() == std::vector<std::string>{ "game:fJumpHeightMin", "ini:fDefaultWorldFOV:Display" });
    setup.settingsView->setSource(SettingSource::Ini);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownSettings() == std::vector<std::string>{ "ini:fDefaultWorldFOV:Display" });

    setup.settingStarts["sYes"] = std::string("Yep");
    setup.settingsView->setKind(std::nullopt);
    setup.settingsView->setSource(std::nullopt);
    setup.settingsView->setChangedOnly(true);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownSettings() == std::vector<std::string>{ "game:sYes" });

    setup.settingsView->setChangedOnly(false);
    setup.panel.setSearchQuery("world fov");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownSettings() == std::vector<std::string>{ "ini:fDefaultWorldFOV:Display" });
}

TEST_CASE("Game settings: each kind is edited as its value is, and an INI setting and a color are read only")
{
    TestSetup setup;
    setup.panel.openPage(1, 1);
    drawFrames(setup.panel, 2);
    const auto setTo = [](const char* name, const char* value) {
        return std::pair<std::string, actions::ParamValues>{ SET_SETTING, { { "setting", std::string(name) }, { "value", std::string(value) } } };
    };

    // the filters folded, every row is in sight
    pressTarget(setup.panel, ROW, "settings.filters");
    drawFrames(setup.panel, 2);
    pressValue(setup.panel, "game:fJumpHeightMin");
    type(setup.panel, "300.25");
    pressValue(setup.panel, "game:iMaxCrimeDistance");
    type(setup.panel, "-40");
    pressValue(setup.panel, "game:sYes");
    type(setup.panel, "Sure");
    pressValue(setup.panel, "game:bAllowMe");
    CHECK(setup.runs == std::vector{ setTo("fJumpHeightMin", "300.25"), setTo("iMaxCrimeDistance", "-40"), setTo("sYes", "Sure"), setTo("bAllowMe", "true") });

    setup.runs.clear();
    pressValue(setup.panel, "game:rColor");
    pressValue(setup.panel, "ini:fDefaultWorldFOV:Display");
    CHECK(setup.runs.empty());
    CHECK(setup.help().find("read only") != std::string::npos);
}

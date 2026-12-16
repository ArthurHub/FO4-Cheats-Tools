#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/items/PowerArmorActions.h"
#include "areas/items/PowerArmorView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "items/PowerArmorSets.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::items::PowerArmorView;
using cheats_tools::items::PowerArmorPiece;
using cheats_tools::items::PowerArmorSets;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * A row's whole rectangle as the last frame drew it, by its key; none where it was not drawn.
     */
    std::optional<ImRect> rowRect(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                return target.rect;
            }
        }
        return std::nullopt;
    }

    // the slots' keywords, in the slots' order
    const std::vector<std::string> SLOT_KEYWORDS{ "dn_PowerArmor_Helmet",
        "dn_PowerArmor_Torso",
        "dn_PowerArmor_LeftArm",
        "dn_PowerArmor_RightArm",
        "dn_PowerArmor_LeftLeg",
        "dn_PowerArmor_RightLeg" };

    /**
     * The pieces of a family in the slots given, form IDs from a base, of a plugin at a rank.
     */
    void addFamily(std::vector<PowerArmorPiece>& pieces, const std::uint32_t base, const std::string& family, const std::vector<std::size_t>& slots,
        const std::string& plugin = "Fallout4.esm", const std::size_t rank = 0)
    {
        for (const auto slot : slots) {
            pieces.push_back({ .formId = base + static_cast<std::uint32_t>(slot),
                .plugin = plugin,
                .pluginRank = rank,
                .localId = (base + static_cast<std::uint32_t>(slot)) & 0xFFFFFF,
                .name = family + " " + SLOT_KEYWORDS[slot].substr(14),
                .keywords = { "ArmorTypePower", "dn_PowerArmor_" + family, SLOT_KEYWORDS[slot] } });
        }
    }

    /**
     * The vanilla load order's five sets, a set whose torso is Automatron's, and a family missing its legs.
     */
    PowerArmorSets testSets()
    {
        const std::vector<std::size_t> all{ 0, 1, 2, 3, 4, 5 };
        std::vector<PowerArmorPiece> pieces;
        addFamily(pieces, 0x154AB0, "X01", all);
        addFamily(pieces, 0x154AC0, "T45", all);
        addFamily(pieces, 0x154AD0, "T51", all);
        addFamily(pieces, 0x154AE0, "T60", all);
        addFamily(pieces, 0x154AF0, "Raider", all);
        addFamily(pieces, 0x154B00, "Tesla", { 0, 2, 3, 4, 5 });
        addFamily(pieces, 0x01000800, "Tesla", { 1 }, "DLCRobot.esm", 2);
        addFamily(pieces, 0x154B10, "Hellcat", { 0, 1, 2, 3 });
        return PowerArmorSets(std::move(pieces));
    }

    /**
     * The panel with Items » Power armor only, over the sets given (none before the game's data is loaded). The host
     * records each Place.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::optional<PowerArmorSets> sets = testSets();
        std::vector<std::string> placed;
        std::shared_ptr<PowerArmorView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<PowerArmorView>(areas::items::PowerArmorHost{ .sets = [this]() -> const PowerArmorSets* {
                                                                                     return sets ? &*sets : nullptr;
                                                                                 },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        CHECK(actionId == areas::items::PLACE_POWER_ARMOR);
                        placed.push_back(std::get<std::string>(params.at("set")));
                        onResult(actions::ActionResult::done("Placed T-60 power armor in front of you."));
                    } });
            panel.setAreas({ { .id = "items", .pages = { { .id = "powerArmor", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * A press in the middle of a row's Place button, in the value's place before the slot.
         */
        void pressPlace(const std::string_view key)
        {
            const auto at = rowRect(key);
            REQUIRE(at);
            const controls::SliderLayout layout;
            for (const bool pressed : { false, false, true, false, false }) {
                test_panel::drawFrame(panel, ImVec2(at->Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, at->GetCenter().y), pressed);
            }
        }
    };
}

TEST_CASE("PowerArmorView: lists each set of the load order in name order, a family missing a slot left out")
{
    TestSetup setup;

    CHECK(setup.view->shownSets() == std::vector<std::string>{ "Raider", "T45", "T51", "T60", "Tesla", "X01" });
    CHECK(targetAt(ROW, "T45"));
    CHECK_FALSE(targetAt(ROW, "Hellcat"));
    CHECK_FALSE(targetAt(ROW, "section:sets"));
}

TEST_CASE("PowerArmorView: a press on Place runs it with the set, and one on its name runs nothing")
{
    TestSetup setup;

    const auto at = rowRect("T60");
    REQUIRE(at);
    for (const bool pressed : { false, false, true, false, false }) {
        test_panel::drawFrame(setup.panel, ImVec2(at->Min.x + 40.0f, at->GetCenter().y), pressed);
    }
    CHECK(setup.placed.empty());

    setup.pressPlace("T60");
    CHECK(setup.placed == std::vector<std::string>{ "T60" });
    pointAt(setup.panel, ROW, "T60");
    CHECK(setup.panel.helpLine().text().find("Placed T-60 power armor in front of you.") != std::string::npos);
}

TEST_CASE("PowerArmorView: the help line says what Place puts down and the plugins of the set's pieces")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "T45");
    CHECK(setup.panel.helpLine().text().find(common::formatText("items.powerArmor.row.help", "T-45", "Fallout4.esm")) != std::string::npos);
    pointAt(setup.panel, ROW, "Tesla");
    CHECK(setup.panel.helpLine().text().find("From Fallout4.esm, DLCRobot.esm.") != std::string::npos);
}

TEST_CASE("PowerArmorView: the search finds a set by its name, and counts it")
{
    TestSetup setup;

    setup.panel.setSearchQuery("t-6");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownSets() == std::vector<std::string>{ "T60" });
    CHECK(setup.view->search(search::SearchQuery("power")) == 6);
    CHECK(setup.view->search(search::SearchQuery("tesla")) == 1);
}

TEST_CASE("PowerArmorView: sets read while the page shows are listed as they come, with no other show")
{
    TestSetup setup;
    setup.sets.reset();
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownSets().empty());

    // the worker's read done
    setup.sets = testSets();
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownSets() == std::vector<std::string>{ "Raider", "T45", "T51", "T60", "Tesla", "X01" });
    CHECK(targetAt(ROW, "T45"));
}

TEST_CASE("PowerArmorView: with no game loaded, and with no set in the load order, it lists none")
{
    TestSetup setup;
    setup.sets.reset();
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownSets().empty());
    CHECK_FALSE(targetAt(ROW, "T45"));
    CHECK(setup.view->search(search::SearchQuery("power")) == 0);

    setup.sets.emplace();
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownSets().empty());
}

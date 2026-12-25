#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/target/InspectView.h"

using namespace cheats_tools;
using target::InspectSection;

namespace
{
    /**
     * A view of a property list drawn alone in a window, with the ray at a line by its place, counted from the first
     * heading's foot.
     */
    std::optional<ui::PointedRow> drawAt(areas::target::InspectView& view, const ImVec2& pointer)
    {
        std::optional<ui::PointedRow> pointed;
        for (int frame = 0; frame < 3; ++frame) {
            ImGui::GetIO().AddMousePosEvent(pointer.x, pointer.y);
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
            ImGui::SetNextWindowSize(ImVec2(800.0f, 600.0f));
            ImGui::Begin("inspect", nullptr, ImGuiWindowFlags_NoDecoration);
            pointed = view.draw(760.0f, 560.0f);
            ImGui::End();
            ImGui::Render();
        }
        return pointed;
    }

    std::uint32_t picked()
    {
        return 0x1234;
    }

    std::vector<f4cf::game::AttachedScript> noScripts(std::uint32_t)
    {
        return {};
    }

    /**
     * The help of the first line the ray finds from the top whose key it is; empty where no line has it.
     */
    std::string helpOf(areas::target::InspectView& view, const std::string& key)
    {
        for (float y = 5.0f; y < 590.0f; y += 8.0f) {
            if (const auto pointed = drawAt(view, ImVec2(300.0f, y)); pointed && pointed->text == key) {
                return pointed->help;
            }
        }
        return {};
    }
}

TEST_CASE("InspectView: a line's help has its whole value with its note, and what the property is")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    areas::target::InspectView view(
        [] {
            return std::optional(std::vector<InspectSection>{
                { .id = "reference", .lines = { { .id = "name", .value = "Raider Waster" }, { .id = "cell", .value = "Corvega Assembly Plant", .note = "exterior -3, -2" } } },
                { .id = "base", .lines = { { .id = "changedBy", .value = "DLCCoast.esm, Patch.esp" } } } });
        },
        picked,
        noScripts);

    CHECK(helpOf(view, "Name") == "Raider Waster.");
    CHECK(helpOf(view, "Cell") == "Corvega Assembly Plant (exterior -3, -2).");
    CHECK(helpOf(view, "Changed by").starts_with("DLCCoast.esm, Patch.esp. The plugins that change"));
    CHECK(helpOf(view, "Lock").empty());
}

TEST_CASE("InspectView: with nothing picked it lists nothing")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    areas::target::InspectView view(
        []() -> std::optional<std::vector<InspectSection>> {
            return std::nullopt;
        },
        picked,
        noScripts);

    CHECK(helpOf(view, "Name").empty());
}

TEST_CASE("InspectView: the pick's scripts, each folded at first, and read again for another pick")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    std::uint32_t pick = 0x1234;
    std::vector<std::uint32_t> reads;
    areas::target::InspectView view(
        [] {
            return std::optional(std::vector<InspectSection>{ { .id = "reference", .lines = { { .id = "name", .value = "Workshop" } } } });
        },
        [&pick] {
            return pick;
        },
        [&reads](const std::uint32_t formId) {
            reads.push_back(formId);
            return std::vector<f4cf::game::AttachedScript>{ { .name = "WorkshopScript",
                .variables = { { .name = "OwnedByPlayer", .property = true, .value = { .kind = f4cf::game::ScriptValue::Kind::Switch, .on = true } } } } };
        });

    const auto help = helpOf(view, "Script WorkshopScript");
    CHECK(help.starts_with("1 line, folded"));
    CHECK(helpOf(view, "OwnedByPlayer").empty());
    REQUIRE_FALSE(reads.empty());
    CHECK(reads.back() == 0x1234);
    pick = 0x5678;
    drawAt(view, ImVec2(0.0f, 0.0f));
    CHECK(reads.back() == 0x5678);
}

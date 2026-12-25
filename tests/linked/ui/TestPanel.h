#pragma once

#include <optional>
#include <string_view>

#include <catch2/catch_test_macros.hpp>
#include <imgui.h>
#include <imgui_internal.h>

#include "../strings/TestTexts.h"
#include "ImGuiTestContext.h"
#include "core/imgui/controls/Sliders.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/Theme.h"
#include "ui/ToolPanel.h"

// The panel in frames of ImGui with no game and no renderer, as the framework's canvas has it in the game, drawn by the
// framework's test context, with targets to find what to press.
namespace test_panel
{
    using namespace cheats_tools;

    // the panel in its pixels, and the supersample the framework draws it at
    constexpr float PANEL_WIDTH = theme::PANEL_WIDTH;
    constexpr float PANEL_HEIGHT = theme::PANEL_HEIGHT;
    constexpr float SUPERSAMPLE = 1.5f;

    // in a row's plain button, as wide as its text: this far left of the slot
    constexpr float PLAIN_BUTTON = 20.0f;

    // a pointer that is on nothing
    constexpr ImVec2 POINTER_AWAY(-1000.0f, -1000.0f);

    /**
     * The framework's test context for the panel: its size, the framework's default theme, the design system's, which
     * the mod draws in, and the supersample; the targets recorded, as devbench records them to find what to press.
     */
    struct PanelContext : f4cf::test::ImGuiTestContext
    {
        PanelContext()
            : ImGuiTestContext(ImVec2(PANEL_WIDTH, PANEL_HEIGHT), f4cf::imgui::Theme{}, SUPERSAMPLE)
        {
            controls::targets().setRecording(true);
        }

        ~PanelContext()
        {
            controls::targets().setRecording(false);
        }

        PanelContext(const PanelContext&) = delete;
        PanelContext& operator=(const PanelContext&) = delete;
    };

    /**
     * A panel of no areas with its registry and session tracker, the mod's English loaded: a setup of a test adds its own
     * page's view and host to it. ImGui's context is made before the panel and goes after it.
     */
    struct PanelFixture
    {
        PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };

        PanelFixture()
        {
            test_texts::loadEnglish();
        }
    };

    /**
     * One frame of the panel, as the framework's canvas draws it. The pointer is where the ray is on the panel, pressed
     * while the trigger is held.
     */
    inline void drawFrame(ui::ToolPanel& panel, const ImVec2 pointer, const bool pressed = false)
    {
        f4cf::test::drawCanvasFrame(
            [&panel] {
                panel.draw();
            },
            pointer,
            pressed);
        // ImGui only counts a user error in a Release build, and shows it in a tooltip of the next frame
        CHECK(GImGui->ErrorCountCurrentFrame == 0);
    }

    inline void drawFrames(ui::ToolPanel& panel, const int count)
    {
        for (int i = 0; i < count; ++i) {
            drawFrame(panel, POINTER_AWAY);
        }
    }

    /**
     * Where a target the last frame drew is, by its kind and key, as devbench finds what to press.
     */
    inline std::optional<ImRect> targetRect(const std::string_view kind, const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == kind && target.key == key) {
                return target.rect;
            }
        }
        return std::nullopt;
    }

    /**
     * The middle of a target the last frame drew.
     */
    inline std::optional<ImVec2> targetAt(const std::string_view kind, const std::string_view key)
    {
        const auto rect = targetRect(kind, key);
        return rect ? std::optional(rect->GetCenter()) : std::nullopt;
    }

    /**
     * Where a row the last frame drew is; the test fails where there is none.
     */
    inline ImRect rowRect(const std::string_view key)
    {
        INFO("row " << key);
        const auto rect = targetRect("row", key);
        REQUIRE(rect);
        return *rect;
    }

    /**
     * A press at a point of the panel: the ray there, the trigger, and the frames after. Returns whether it acted in one
     * of its frames.
     */
    inline bool pressAt(ui::ToolPanel& panel, const ImVec2 at)
    {
        bool acted = false;
        for (const bool pressed : { false, false, true, false, false }) {
            drawFrame(panel, at, pressed);
            acted = acted || panel.pressActed();
        }
        return acted;
    }

    /**
     * A press on the middle of a target the last frame drew. Returns whether it acted.
     */
    inline bool pressTarget(ui::ToolPanel& panel, const std::string_view kind, const std::string_view key)
    {
        const auto at = targetAt(kind, key);
        REQUIRE(at.has_value());
        return pressAt(panel, *at);
    }

    /**
     * A press on the name of a row the last frame drew, at its left, which moves a stepper to its next choice.
     */
    inline void pressName(ui::ToolPanel& panel, const std::string_view key)
    {
        const auto row = rowRect(key);
        pressAt(panel, ImVec2(row.Min.x + 20.0f, row.GetCenter().y));
    }

    /**
     * A press on a row the last frame drew, this far left of the slot at its right end, which Reset or the star is in.
     * Returns whether it acted.
     */
    inline bool pressBeforeSlot(ui::ToolPanel& panel, const std::string_view key, const float fromSlot)
    {
        const auto row = rowRect(key);
        return pressAt(panel, ImVec2(row.Max.x - ui::slotWidth() - fromSlot, row.GetCenter().y));
    }

    /**
     * A press on the middle of a row's own button (Go, Open, Load, Place), in the value's place before the slot. Returns
     * whether it acted.
     */
    inline bool pressButton(ui::ToolPanel& panel, const std::string_view key)
    {
        return pressBeforeSlot(panel, key, controls::SliderLayout{}.valueWidth * 0.5f);
    }

    /**
     * A press on the favorite star of a row the last frame drew, in the slot at its right end.
     */
    inline void pressStar(ui::ToolPanel& panel, const std::string_view key)
    {
        const auto row = rowRect(key);
        pressAt(panel, ImVec2(row.Max.x - ui::look().controlHeight * 0.5f, row.GetCenter().y));
    }

    /**
     * The ray on a target the last frame drew, for the frames ImGui needs to find what it is on.
     */
    inline void pointAt(ui::ToolPanel& panel, const std::string_view kind, const std::string_view key)
    {
        const auto at = targetAt(kind, key);
        REQUIRE(at.has_value());
        for (int i = 0; i < 3; ++i) {
            drawFrame(panel, *at);
        }
    }
}

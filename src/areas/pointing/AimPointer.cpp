#include "AimPointer.h"

#include <algorithm>
#include <utility>

#include <imgui.h>

#include "ui/Drawing.h"
#include "ui/Theme.h"
#ifdef ENABLE_FALLOUT_VR
#include "vr/debug/DebugDraw.h"
#include "vr/imgui/ImGuiPointer.h"
#include "vr/input/VRControllersManager.h"
#include "vr/input/VRControllersSuppressor.h"
#else
#include "core/imgui/ImGuiCanvas.h"
#include "flat/game/GameInput.h"
#include "flat/game/ScreenRay.h"
#include "flat/render/ScreenSize.h"
#endif

using f4cf::game::Ray;

namespace
{
#ifdef ENABLE_FALLOUT_VR
    // the owner the buttons are kept from the game under
    constexpr auto SUPPRESS_KEY = "CheatsToolsPointing";
    constexpr auto PRESS_BUTTON = vr::k_EButton_SteamVR_Trigger;
    // B on the right hand's controller, Y on the left's, the menu button of a wand
    constexpr auto STOP_BUTTON = vr::k_EButton_ApplicationMenu;

    // in game units: the mark's radius and the text's height over it, both kept the same in sight at any distance
    constexpr float SPOT_RADIUS = 1.0f;
    constexpr float TEXT_OVER = 14.0f;
    // the ray's end where it meets nothing
    constexpr float OPEN_RAY = 1000.0f;
    // the arrow the way what is placed would face, past its box's middle
    constexpr float FACING_ARROW = 60.0f;

    input::Hand handOf(const bool primary)
    {
        return primary ? input::Hand::Primary : input::Hand::Offhand;
    }

    debug::Color accent()
    {
        constexpr auto color = cheats_tools::theme::color::ACCENT;
        return debug::Color::rgba(static_cast<std::uint8_t>(color >> IM_COL32_R_SHIFT & 0xFF),
            static_cast<std::uint8_t>(color >> IM_COL32_G_SHIFT & 0xFF),
            static_cast<std::uint8_t>(color >> IM_COL32_B_SHIFT & 0xFF));
    }
#else
    constexpr std::uint32_t ESCAPE_KEY = 0x1B;
    constexpr float LINE_WIDTH = 2.0f;
    // what a notch of the mouse's wheel turns, 15 degrees
    constexpr float WHEEL_RADIANS = 0.2617994f;
    // the line the way what is placed would face, in game units
    constexpr float FACING_LINE = 60.0f;
    constexpr float SPOT_RADIUS = 7.0f;
    // the text from the mouse, so the cursor does not cover it, and its plate's margin
    constexpr float TEXT_FROM_MOUSE = 24.0f;
    constexpr float TEXT_MARGIN = 8.0f;
    // the text's height as a share of the screen's
    constexpr float TEXT_HEIGHT = 0.022f;
#endif
}

namespace cheats_tools::areas::pointing
{
#ifdef ENABLE_FALLOUT_VR
    /**
     * The hand is the one that pressed the panel last, and its two buttons, and its thumbstick where it turns, are kept
     * from the game until the end.
     */
    AimPointer::AimPointer(const bool turns)
        : _primaryHand(f4cf::imgui::pointer().state().primaryHand),
          _turns(turns)
    {
        if (turns) {
            input::suppressor().suppressAxis(SUPPRESS_KEY, handOf(_primaryHand), input::Axis::Thumbstick);
        }
        input::suppressor().suppress(SUPPRESS_KEY, handOf(_primaryHand), PRESS_BUTTON);
        input::suppressor().suppress(SUPPRESS_KEY, handOf(_primaryHand), STOP_BUTTON);
    }

    AimPointer::~AimPointer()
    {
        input::suppressor().release(SUPPRESS_KEY);
    }

    AimInput AimPointer::read()
    {
        const auto& controllers = input::controllers();
        const auto hand = handOf(_primaryHand);
        const auto now = std::chrono::steady_clock::now();
        const float seconds = _readAt ? std::chrono::duration<float>(now - *_readAt).count() : 0.0f;
        _readAt = now;
        return { .ray = f4cf::imgui::pointer().handRay(_primaryHand),
            .press = _press.update(controllers.isPressHeldDown(hand, PRESS_BUTTON)),
            .stop = _stop.update(controllers.isPressHeldDown(hand, STOP_BUTTON)),
            .turn = _turns ? cheats_tools::pointing::turnedBy(controllers.getThumbstickValue(hand).x, seconds) : 0.0f };
    }

    /**
     * The ray to what it is on, a mark there, or the thing's box, and the text over it, for this frame, through walls.
     */
    void AimPointer::draw(const Ray& ray, const AimMark& mark)
    {
        const auto color = accent();
        const auto end = mark.position.value_or(ray.origin + ray.direction * OPEN_RAY);
        debug::dd().line(ray.origin, end, color);
        if (mark.box) {
            debug::dd().boxObb(mark.box->transform, mark.box->halfSize, false, color);
        } else if (mark.position) {
            debug::dd().sphere(end, SPOT_RADIUS, true, color);
        }
        if (mark.box && mark.facing) {
            debug::dd().arrow(mark.box->transform.translate, *mark.facing, mark.box->halfSize.y + FACING_ARROW, color);
        }
        const auto at = mark.position ? end : ray.origin + ray.direction * (OPEN_RAY * 0.2f);
        debug::dd().label(mark.text, at + RE::NiPoint3(0.0f, 0.0f, TEXT_OVER), color);
    }
#else
    /**
     * A canvas over the whole screen that takes the mouse, showing only the marks.
     */
    AimPointer::AimPointer(const bool)
    {
        const auto screen = f4cf::render::screenSize();
        _screen = std::make_unique<f4cf::imgui::Canvas>("CheatsToolsPointing", screen.width, screen.height);
        _screen->setDedicated(true);
        _screen->setPixelSize(screen.width, screen.height);
        _screen->setPadding(0.0f);
        _screen->setInteractive(true);
        _screen->setPlacement([](f4cf::imgui::CanvasPlacement&) {
            return true;
        });
        _screen->setContent([this] {
            drawScreen();
        });
    }

    AimPointer::~AimPointer() = default;

    AimInput AimPointer::read()
    {
        const auto& keys = f4cf::game::GameInput::get();
        AimInput input;
        if (_mouse) {
            input.ray = f4cf::game::getScreenRay({ .x = _mouse->x, .y = _mouse->y });
        }
        input.press = _press.update((_mouse && _mouse->left) || keys.isHeld(f4cf::game::GameInput::GAMEPAD_A));
        input.turn = std::exchange(_wheel, 0.0f) * WHEEL_RADIANS;
        input.stop = _stop.update((_mouse && _mouse->right) || keys.isHeld(f4cf::game::GameInput::GAMEPAD_B) || keys.isHeld(ESCAPE_KEY));
        return input;
    }

    /**
     * Keeps the mark for the canvas's frame, which comes after the mod's.
     */
    void AimPointer::draw([[maybe_unused]] const Ray& ray, const AimMark& mark)
    {
        _mark = mark;
    }

    /**
     * The canvas's frame: takes the mouse, and draws the thing's box, or the spot's circle, and the text beside the mouse.
     */
    void AimPointer::drawScreen()
    {
        const auto at = ImGui::GetMousePos();
        if (ImGui::IsMousePosValid(&at)) {
            _mouse = Mouse{ .x = at.x, .y = at.y, .left = ImGui::IsMouseDown(ImGuiMouseButton_Left), .right = ImGui::IsMouseDown(ImGuiMouseButton_Right) };
        }
        _wheel += ImGui::GetIO().MouseWheel;
        const auto drawList = ImGui::GetWindowDrawList();
        constexpr auto color = theme::color::ACCENT;
        if (_mark.box) {
            const auto corners = cornersOf(*_mark.box);
            for (const auto& edge : BOX_EDGES) {
                const auto from = f4cf::game::getScreenPixel(corners[edge[0]]);
                const auto to = f4cf::game::getScreenPixel(corners[edge[1]]);
                if (from && to) {
                    drawList->AddLine(ImVec2(from->x, from->y), ImVec2(to->x, to->y), color, LINE_WIDTH);
                }
            }
            if (_mark.facing) {
                const auto& middle = _mark.box->transform.translate;
                const auto from = f4cf::game::getScreenPixel(middle);
                const auto to = f4cf::game::getScreenPixel(middle + *_mark.facing * (_mark.box->halfSize.y + FACING_LINE));
                if (from && to) {
                    drawList->AddLine(ImVec2(from->x, from->y), ImVec2(to->x, to->y), color, LINE_WIDTH);
                    drawList->AddCircleFilled(ImVec2(to->x, to->y), SPOT_RADIUS, color);
                }
            }
        } else if (_mark.position) {
            if (const auto spot = f4cf::game::getScreenPixel(*_mark.position)) {
                drawList->AddCircle(ImVec2(spot->x, spot->y), SPOT_RADIUS, color, 0, LINE_WIDTH);
            }
        }
        if (!_mouse || _mark.text.empty()) {
            return;
        }
        const auto size = ImGui::GetIO().DisplaySize;
        ImGui::PushFont(nullptr, size.y * TEXT_HEIGHT);
        const auto extent = ImGui::CalcTextSize(_mark.text.c_str());
        // beside the mouse, and on the screen near its right and bottom edges too
        const ImVec2 text((std::min)(_mouse->x + TEXT_FROM_MOUSE, size.x - extent.x - TEXT_MARGIN), (std::min)(_mouse->y + TEXT_FROM_MOUSE, size.y - extent.y - TEXT_MARGIN));
        drawList->AddRectFilled(ImVec2(text.x - TEXT_MARGIN, text.y - TEXT_MARGIN),
            ImVec2(text.x + extent.x + TEXT_MARGIN, text.y + extent.y + TEXT_MARGIN),
            ui::colors().plate,
            ui::look().frameRounding);
        drawList->AddText(text, color, _mark.text.c_str());
        ImGui::PopFont();
    }
#endif
}

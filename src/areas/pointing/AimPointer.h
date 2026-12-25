#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include "areas/ReferenceBox.h"
#include "core/game/Pointing.h"
#include "pointing/Pointing.h"

#ifndef ENABLE_FALLOUT_VR
namespace f4cf::imgui
{
    class Canvas;
}
#endif

namespace cheats_tools::areas::pointing
{
    /**
     * What the pointing hand or mouse did in a frame: its ray, none without a hand or before the mouse is known, whether a
     * press or a stop is over, and how far it turned what is placed, in radians clockwise.
     */
    struct AimInput
    {
        std::optional<f4cf::game::Ray> ray;
        bool press = false;
        bool stop = false;
        float turn = 0.0f;
    };

    /**
     * How what the ray is on is shown: where it meets it, none for the sky, the box of a thing, the way what is placed
     * would face, and the text beside it.
     */
    struct AimMark
    {
        std::optional<RE::NiPoint3> position;
        std::optional<ReferenceBox> box;
        std::optional<RE::NiPoint3> facing;
        std::string text;
    };

    /**
     * What the player points with, from its making to its end. In VR the hand that pressed the row, with the panel
     * pointer's ray: its trigger presses and its B (the menu button) stops, both kept from the game. On flat the mouse
     * over the whole screen, which takes the game's input: a click presses, a right click or Escape stops, on a gamepad A
     * and B. One that `turns` takes the hand's thumbstick from the game too, or on flat the mouse's wheel. Read and drawn in
     * each frame, on the game thread.
     */
    class AimPointer
    {
    public:
        explicit AimPointer(bool turns);
        ~AimPointer();

        AimPointer(const AimPointer&) = delete;
        AimPointer& operator=(const AimPointer&) = delete;

        AimInput read();
        void draw(const f4cf::game::Ray& ray, const AimMark& mark);

    private:
        cheats_tools::pointing::PressWatch _press;
        cheats_tools::pointing::PressWatch _stop;
#ifdef ENABLE_FALLOUT_VR
        bool _primaryHand = true;
        bool _turns = false;
        std::optional<std::chrono::steady_clock::time_point> _readAt;
#else
        void drawScreen();

        /**
         * The mouse as the canvas's last frame had it, in the screen's pixels.
         */
        struct Mouse
        {
            float x = 0.0f;
            float y = 0.0f;
            bool left = false;
            bool right = false;
        };

        std::unique_ptr<f4cf::imgui::Canvas> _screen;
        std::optional<Mouse> _mouse;
        // how far the wheel was turned since the last read, in notches
        float _wheel = 0.0f;
        AimMark _mark;
#endif
    };
}

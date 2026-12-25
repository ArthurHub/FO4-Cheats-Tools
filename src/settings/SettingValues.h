#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "core/game/HeldSettings.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::settings
{
    using f4cf::game::SettingValue;

    // the largest whole number a slider and a typed value take: a float has every whole number up to it
    inline constexpr double MOST_WHOLE = 16'000'000.0;

    // the most decimals a number is shown and typed with
    inline constexpr int MOST_DECIMALS = 6;

    /**
     * The slider a number is edited with: its range, its step, and the decimals it is shown with.
     */
    struct NumberRange
    {
        float min = 0.0f;
        float max = 1.0f;
        float step = 0.0f;
        int decimals = 0;
    };

    std::string valueText(const SettingValue& value);
    std::optional<SettingValue> parseValue(const SettingValue& like, std::string_view text);
    bool sameValue(const SettingValue& a, const SettingValue& b);
    bool isWhole(double number);
    NumberRange rangeFor(double start, double now, bool whole);
}

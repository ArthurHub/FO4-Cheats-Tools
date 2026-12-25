#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::pointing
{
    /**
     * Where a spawn goes: in front of the player, or where the player points, which the run asks for once it is pressed.
     */
    enum class Where : std::uint8_t
    {
        InFront,
        Pointed,
    };

    // the choices by their ids, in the row's order
    inline constexpr std::array<std::string_view, 2> WHERE_IDS{ "inFront", "pointed" };

    std::optional<Where> whereById(std::string_view id);
    std::string_view whereId(Where where);

    /**
     * A button watched for a press of its own: one that was down as the watch began, as the trigger that pressed the row,
     * counts only once it was let go. A press counts as it is let go, so the game never gets its end.
     */
    class PressWatch
    {
    public:
        bool update(bool down);

    private:
        bool _wasUp = false;
        bool _pressed = false;
    };

    float turnedBy(float stick, float seconds);
    std::size_t nextThing(std::span<const std::uint32_t> met, std::uint32_t picked);
    std::optional<float> distanceToBox(const std::array<float, 3>& origin, const std::array<float, 3>& direction, const std::array<float, 3>& halfSize);
}

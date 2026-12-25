#include "Pointing.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cheats_tools::pointing
{
    std::optional<Where> whereById(const std::string_view id)
    {
        const auto found = std::ranges::find(WHERE_IDS, id);
        return found != WHERE_IDS.end() ? std::optional(static_cast<Where>(found - WHERE_IDS.begin())) : std::nullopt;
    }

    std::string_view whereId(const Where where)
    {
        return WHERE_IDS[static_cast<std::size_t>(where)];
    }

    /**
     * Whether a press of the button is over in this frame; `down` is the button's state now, asked each frame.
     */
    bool PressWatch::update(const bool down)
    {
        if (!down) {
            _wasUp = true;
            const bool done = _pressed;
            _pressed = false;
            return done;
        }
        _pressed = _pressed || _wasUp;
        return false;
    }

    /**
     * How far a thumbstick pushed sideways, -1 to 1, turns what is placed in some seconds, in radians clockwise: a little
     * turns slowly, for a last touch, and under a quarter of the way not at all. A frame that took long turns no more
     * than a tenth of a second does.
     */
    float turnedBy(const float stick, const float seconds)
    {
        constexpr float DEAD_ZONE = 0.25f;
        constexpr float RADIANS_A_SECOND = 2.6f;
        constexpr float MOST_SECONDS = 0.1f;
        const float push = (std::clamp(std::abs(stick), DEAD_ZONE, 1.0f) - DEAD_ZONE) / (1.0f - DEAD_ZONE);
        return std::copysign(push * push * RADIANS_A_SECOND * std::clamp(seconds, 0.0f, MOST_SECONDS), stick);
    }

    /**
     * The place of the thing a pick takes of those the ray meets, nearest first, by their form IDs: the nearest, or, where
     * what is picked already is among them, the one behind it, and after the last the nearest again. 0 for none met.
     */
    std::size_t nextThing(const std::span<const std::uint32_t> met, const std::uint32_t picked)
    {
        const auto found = std::ranges::find(met, picked);
        const auto place = static_cast<std::size_t>(found - met.begin());
        return found == met.end() || place + 1 == met.size() ? 0 : place + 1;
    }

    /**
     * How far along a ray it comes into a box around the zero point, the ray given in the box's own space; none where it
     * misses the box, or starts in it, as the player stands in a trigger volume.
     */
    std::optional<float> distanceToBox(const std::array<float, 3>& origin, const std::array<float, 3>& direction, const std::array<float, 3>& halfSize)
    {
        // a direction this flat never crosses the two sides of that axis
        constexpr float FLAT = 1e-6f;
        float in = -std::numeric_limits<float>::infinity();
        float out = std::numeric_limits<float>::infinity();
        for (std::size_t axis = 0; axis < 3; ++axis) {
            if (std::abs(direction[axis]) < FLAT) {
                if (std::abs(origin[axis]) > halfSize[axis]) {
                    return std::nullopt;
                }
                continue;
            }
            const float one = (-halfSize[axis] - origin[axis]) / direction[axis];
            const float other = (halfSize[axis] - origin[axis]) / direction[axis];
            in = (std::max)(in, (std::min)(one, other));
            out = (std::min)(out, (std::max)(one, other));
        }
        return in <= out && in > 0.0f ? std::optional(in) : std::nullopt;
    }
}

#include "Bones.h"

#include <algorithm>
#include <array>

namespace cheats_tools::debugviews
{
    /**
     * Whether a node of an actor's skeleton is drawn as a bone, by its name: not the helpers beside the bones, which skin
     * and armor hang on, nor the cameras'.
     */
    bool isDrawnBone(const std::string_view name)
    {
        constexpr std::array<std::string_view, 4> helpers{ "_skin", "_Skin", "_Armor", "Cam" };
        return !name.empty() && std::ranges::none_of(helpers, [name](const std::string_view helper) {
            return name.contains(helper);
        });
    }
}

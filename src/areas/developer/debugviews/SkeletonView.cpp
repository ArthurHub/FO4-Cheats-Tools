#include "SkeletonView.h"

#include <vector>

#include "debugviews/Bones.h"

#ifdef ENABLE_FALLOUT_VR
#include <imgui.h>

#include "Config.h"
#include "ui/Theme.h"
#include "vr/debug/DebugDraw.h"
#endif

namespace
{
#ifdef ENABLE_FALLOUT_VR
    // the cross at each bone's joint, half as wide, in game units
    constexpr float JOINT_SIZE = 0.8f;
    // the bones' names beside the size of the references' names, as many stand close together
    constexpr float NAME_SCALE = 0.5f;
#endif

    /**
     * A bone of a skeleton: its node, and the bone it hangs on, null for the first.
     */
    struct Bone
    {
        const RE::NiAVObject* node = nullptr;
        const RE::NiAVObject* parent = nullptr;
    };

    /**
     * The bones at and under a node, each after the one it hangs on. A model attached to a bone, as a weapon, is none, nor
     * is what hangs on a node that is not drawn.
     */
    void addBones(const RE::NiNode& node, const RE::NiAVObject* parent, std::vector<Bone>& bones)
    {
        bones.push_back({ .node = &node, .parent = parent });
        for (const auto& child : node.children) {
            const auto childNode = child ? child->IsNode() : nullptr;
            if (childNode && !childNode->IsFadeNode() && cheats_tools::debugviews::isDrawnBone(childNode->name.c_str())) {
                addBones(*childNode, &node, bones);
            }
        }
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * Draws an actor's skeleton for this frame, in the overlay's layer that is set: `lines` a line from each bone to the
     * one it hangs on and a cross at its joint, `names` the bones' names. How many bones it has, 0 where its 3D is not
     * loaded. VR only: elsewhere it only counts.
     */
    std::size_t drawSkeleton(RE::Actor& actor, [[maybe_unused]] const bool lines, [[maybe_unused]] const bool names)
    {
        const auto model = actor.Get3D();
        const auto root = model ? RE::NiNodeUtils::FindNode(model, "Root", 2) : nullptr;
        if (!root) {
            return 0;
        }
        std::vector<Bone> bones;
        for (const auto& child : root->children) {
            const auto node = child ? child->IsNode() : nullptr;
            if (node && !node->IsFadeNode() && cheats_tools::debugviews::isDrawnBone(node->name.c_str())) {
                addBones(*node, nullptr, bones);
            }
        }
#ifdef ENABLE_FALLOUT_VR
        constexpr auto accent = theme::color::ACCENT;
        const auto color = debug::Color::rgba(static_cast<std::uint8_t>(accent >> IM_COL32_R_SHIFT & 0xFF),
            static_cast<std::uint8_t>(accent >> IM_COL32_G_SHIFT & 0xFF),
            static_cast<std::uint8_t>(accent >> IM_COL32_B_SHIFT & 0xFF));
        auto& dd = debug::dd();
        for (const auto& [node, parent] : bones) {
            const auto& at = node->world.translate;
            if (lines) {
                dd.point(at, JOINT_SIZE, false, color);
                if (parent) {
                    dd.line(parent->world.translate, at, color);
                }
            }
            if (names) {
                dd.label(node->name.c_str(), at + RE::NiPoint3(0.0f, 0.0f, JOINT_SIZE), debug::colors::White, g_config.debugNamesSize * NAME_SCALE);
            }
        }
#endif
        return bones.size();
    }
}

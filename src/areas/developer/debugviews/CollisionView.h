#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/game/Collision.h"
#include "debugviews/CollisionKinds.h"

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * The collision of what is near the player, drawn as the physics world has it: each body's shape in its layer's color,
     * moving with it, of the kinds whose switch is on. Game thread. VR only: elsewhere nothing turns it on.
     */
    class CollisionView
    {
    public:
        bool& shown(cheats_tools::debugviews::CollisionKind kind);
        bool anyShown() const;
        void scan(float within);
        void draw(float within);
        void clear();
        std::string detail() const;
        nlohmann::json read(std::size_t most) const;

    private:
        /**
         * What is drawn of a body beside its shape, found as the bodies are: its kind and color, its label where it is
         * named, and the edges near the player of a mesh too large to draw whole.
         */
        struct Look
        {
            cheats_tools::debugviews::CollisionKind kind = cheats_tools::debugviews::CollisionKind::Static;
            cheats_tools::debugviews::KindColor color;
            std::string label;
            std::optional<std::vector<std::uint32_t>> nearEdges;
        };

        std::size_t drawShape(const f4cf::game::CollisionBody& body, Look& look, float within, std::size_t linesLeft);

        std::array<bool, cheats_tools::debugviews::COLLISION_KINDS.size()> _shown{};
        std::vector<f4cf::game::CollisionBody> _bodies;
        std::unordered_map<std::uint32_t, Look> _looks;
        f4cf::game::CollisionMeshes _meshes;
        std::optional<std::chrono::steady_clock::time_point> _scannedAt;
        // where the player was as the bodies were found, at their waist
        RE::NiPoint3 _from;
        std::size_t _inRange = 0;
        std::size_t _unbuilt = 0;
        std::size_t _lines = 0;
        std::size_t _asBoxes = 0;
        double _scanMs = 0.0;
        double _buildMs = 0.0;
        double _drawMs = 0.0;
    };
}

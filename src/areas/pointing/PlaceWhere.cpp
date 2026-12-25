#include "PlaceWhere.h"

#include <array>
#include <cmath>
#include <numbers>
#include <utility>

#include "Aiming.h"
#include "actors/Spawning.h"
#include "core/common/Texts.h"
#include "core/game/PlayerNodes.h"
#include "core/imgui/controls/Labelled.h"
#include "pointing/Pointing.h"
#include "ui/Rows.h"

using cheats_tools::actions::ActionResult;
using cheats_tools::pointing::Where;

namespace
{
    // the Where row's choice, one for every spawn, kept while the game runs
    Where g_where = Where::InFront;

    /**
     * The origin whose first spot is the one pointed at, the rows going on away from the player, so what is placed faces
     * them.
     */
    cheats_tools::areas::pointing::PlaceOrigin originAt(const RE::PlayerCharacter& player, const RE::NiPoint3& spot)
    {
        const auto from = player.GetPosition();
        const float x = spot.x - from.x;
        const float y = spot.y - from.y;
        const float heading = std::hypot(x, y) > 1.0f ? std::atan2(x, y) : player.data.angle.z;
        const auto offset = cheats_tools::actors::worldOffset({ .forward = cheats_tools::actors::FIRST_ROW_DISTANCE }, heading);
        return { .position = RE::NiPoint3(spot.x - offset.x, spot.y - offset.y, spot.z), .heading = heading };
    }

    /**
     * Where an object's front is from its heading, in radians. A seat's is along it, as the actor in it looks that way; the
     * game's models have the side one uses behind it: a workbench, a container, a door.
     */
    float frontOf(const RE::TESBoundObject& object)
    {
        const auto furniture = object.As<RE::TESFurniture>();
        return furniture && furniture->wbData.type == RE::WorkbenchData::Type::kNone ? 0.0f : std::numbers::pi_v<float>;
    }
}

namespace cheats_tools::areas::pointing
{
    actions::ParamDef whereParam()
    {
        return { .name = WHERE_PARAM, .type = actions::ParamType::String, .defaultValue = actions::Value(std::string()) };
    }

    /**
     * Places something where the run's `where` says, or the Where row where it says nothing: in front of the player at
     * once, or, once they point at a spot, there. `name` is what is placed, for the help line; `place` is given the origin.
     * The player is loaded. A spawn's action that calls it is one that `pends`.
     */
    ActionResult placeWhere(const actions::Params& params, const std::string& name, std::function<ActionResult(const PlaceOrigin&)> place)
    {
        const auto& id = params.getString(WHERE_PARAM);
        const auto where = id.empty() ? std::optional(g_where) : cheats_tools::pointing::whereById(id);
        if (!where) {
            return ActionResult::refused(common::formatText("pointing.where.unknown", id));
        }
        if (*where == Where::InFront) {
            const auto player = f4cf::game::getPlayer();
            return place({ .position = player->GetPosition(), .heading = player->data.angle.z });
        }
        return aim({ .waiting = common::formatText("pointing.waiting", name), .press = "pointing.press.place", .then = [place = std::move(place)](const Aimed& aimed) {
                        const auto player = f4cf::game::getLoadedPlayer();
                        return player ? place(originAt(*player, standingSpot(aimed))) : ActionResult::refused(common::text("player.noGame"));
                    } });
    }

    /**
     * Places an object where the player points: its box is shown there, standing on the ground, and turned by them, until
     * the press. `name` is what is placed, for the help line; `place` is given its position and heading. The player is
     * loaded. An action that calls it is one that `pends`.
     */
    ActionResult placeWithPreview(RE::TESBoundObject& object, const std::string& name, std::function<ActionResult(const RE::NiPoint3&, float)> place)
    {
        return aim({ .waiting = common::formatText("pointing.waitingPreview", name),
            .press = "pointing.press.place",
            .then =
                [place = std::move(place)](const Aimed& aimed) {
                    return f4cf::game::getLoadedPlayer() ? place(aimed.position, aimed.heading) : ActionResult::refused(common::text("player.noGame"));
                },
            .preview = AimPreview{ .low = object.GetBoundMin(), .high = object.GetBoundMax(), .front = frontOf(object) } });
    }

    /**
     * The Where row, on each page that spawns: In front of me or Where I point, one choice for all of them.
     */
    std::optional<ui::PointedRow> drawWhere(const ImVec2& pos)
    {
        const std::array names{ common::text("pointing.where.inFront"), common::text("pointing.where.pointed") };
        const std::array<std::string_view, 2> texts{ names[0], names[1] };
        const auto label = common::text(WHERE_KEY);
        auto chosen = static_cast<std::size_t>(g_where);
        ImGui::SetCursorScreenPos(pos);
        if (f4cf::imgui::controls::labelledStepper(label, chosen, texts, { .slot = ui::slotWidth(), .key = WHERE_KEY }) && chosen < texts.size()) {
            g_where = static_cast<Where>(chosen);
        }
        if (ImGui::IsItemHovered()) {
            return ui::PointedRow{ .text = label, .help = common::text("pointing.where.help") };
        }
        return std::nullopt;
    }
}

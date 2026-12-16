#include "Workshops.h"

#include <format>

#include "core/game/Forms.h"
#include "core/game/PlayerNodes.h"
#include "core/game/Settlements.h"

using json = nlohmann::json;
using f4cf::game::getLoadedPlayer;

namespace
{
    // the workshop's actor values of its build size, read here as they are now, beside their base (getBuildLimit)
    constexpr std::uint32_t WORKSHOP_MAX_TRIANGLES = 0x00000349;
    constexpr std::uint32_t WORKSHOP_MAX_DRAWS = 0x0000034B;

    float actorValue(const RE::TESObjectREFR& reference, const std::uint32_t formId)
    {
        const auto info = RE::TESForm::GetFormByID<RE::ActorValueInfo>(formId);
        return info ? reference.GetActorValue(*info) : 0.0f;
    }
}

namespace cheats_tools::areas::world
{
    /**
     * For devbench's `workshops`: the settlement the player is in, its workshop, build size, happiness and resource
     * objects, each its form, name and whether damaged; null outside a settlement.
     */
    json readWorkshops()
    {
        const auto workshop = f4cf::game::getSettlementWorkshop();
        if (!workshop) {
            return { { "settlement", nullptr }, { "loaded", getLoadedPlayer() != nullptr } };
        }
        const auto limit = f4cf::game::getBuildLimit(*workshop);
        json resources = json::array();
        int damaged = 0;
        for (const auto& [reference, isDamaged] : f4cf::game::getSettlementObjects(*workshop)) {
            damaged += isDamaged ? 1 : 0;
            resources.push_back(
                { { "formId", std::format("{:08X}", reference->GetFormID()) }, { "name", f4cf::game::getFormName(*reference->GetObjectReference()) }, { "damaged", isDamaged } });
        }
        return { { "settlement", f4cf::game::getSettlementName(*workshop) },
            { "workshop", std::format("{:08X}", workshop->GetFormID()) },
            { "buildSize",
                { { "triangles", actorValue(*workshop, WORKSHOP_MAX_TRIANGLES) },
                    { "trianglesBase", limit.triangles },
                    { "draws", actorValue(*workshop, WORKSHOP_MAX_DRAWS) },
                    { "drawsBase", limit.draws } } },
            { "happiness", f4cf::game::getSettlementHappiness(*workshop) },
            { "resources", resources.size() },
            { "damaged", damaged },
            { "resourceObjects", resources },
            { "resourceValues", f4cf::game::getSettlementResources().size() } };
    }
}

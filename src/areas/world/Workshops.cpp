#include "Workshops.h"

#include <format>

#include "core/common/CommonUtils.h"
#include "items/GameText.h"

using json = nlohmann::json;

namespace
{
    // Fallout4.esm's WorkshopItemKeyword, the keyword an object built in a settlement links to its workshop by (the
    // engine's Workshop::GetWorkshopLinkedRefKeyword)
    constexpr std::uint32_t WORKSHOP_ITEM_KEYWORD = 0x00054BA6;

    // the workshop's actor values: its build size and its happiness
    constexpr std::uint32_t WORKSHOP_MAX_TRIANGLES = 0x00000349;
    constexpr std::uint32_t WORKSHOP_MAX_DRAWS = 0x0000034B;
    constexpr std::uint32_t WORKSHOP_HAPPINESS = 0x00129157;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * The actor values of the load order that are workshop resources (food, water, safety, power...): of the resource
     * type and not depreciated, as Papyrus GetWorkshopResourceObjects walks them with no actor value given (VR
     * 0x1414B2208).
     */
    std::vector<RE::ActorValueInfo*> resourceActorValues()
    {
        std::vector<RE::ActorValueInfo*> values;
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return values;
        }
        for (const auto info : dataHandler->GetFormArray<RE::ActorValueInfo>()) {
            if (info && info->GetAVType() == RE::ActorValue::AVType::kResource && !info->GetFlags().any(RE::ActorValue::Flags::kDepreciated)) {
                values.push_back(info);
            }
        }
        return values;
    }

    float actorValue(RE::TESObjectREFR& reference, std::uint32_t formId, const bool base)
    {
        const auto info = RE::TESForm::GetFormByID<RE::ActorValueInfo>(formId);
        if (!info) {
            return 0.0f;
        }
        return base ? reference.GetBaseActorValue(*info) : reference.GetActorValue(*info);
    }
}

namespace cheats_tools::areas::world
{
    /**
     * The workshop of the settlement the player is in, the engine's own find (Workshop::FindNearestValidWorkshop, as
     * the workshop menu finds it); null outside a settlement or with no game.
     */
    RE::TESObjectREFR* settlementWorkshop()
    {
        const auto player = loadedPlayer();
        return player ? RE::Workshop::FindNearestValidWorkshop(*player) : nullptr;
    }

    /**
     * A settlement's name: the location its workshop is in, else the workshop's own name.
     */
    std::string settlementName(RE::TESObjectREFR& workshop)
    {
        if (const auto location = workshop.GetCurrentLocation()) {
            if (auto name = items::gameTextToUtf8(RE::TESFullName::GetFullName(*location, false)); !name.empty()) {
                return name;
            }
        }
        return items::gameTextToUtf8(RE::TESFullName::GetFullName(*workshop.GetObjectReference(), false));
    }

    /**
     * The workshop's resource objects: the references linked to it by WorkshopItemKeyword, neither deleted nor
     * disabled, with a resource value of a base above 0, each damaged where one is below its base. The engine keeps the
     * links on the workshop (ExtraLinkedRefChildren), which Papyrus GetWorkshopResourceObjects walks; it has no engine
     * function of its own.
     */
    std::vector<WorkshopResource> workshopResources(RE::TESObjectREFR& workshop)
    {
        std::vector<WorkshopResource> resources;
        const auto keyword = RE::TESForm::GetFormByID<RE::BGSKeyword>(WORKSHOP_ITEM_KEYWORD);
        const auto children = workshop.extraList ? workshop.extraList->GetByType<RE::ExtraLinkedRefChildren>() : nullptr;
        if (!keyword || !children) {
            return resources;
        }
        const auto values = resourceActorValues();
        for (const auto& child : children->Children()) {
            if (child.keyword != keyword) {
                continue;
            }
            auto reference = child.child.get();
            if (!reference || reference->IsDeleted() || reference->IsDisabled()) {
                continue;
            }
            bool resource = false;
            bool damaged = false;
            for (const auto info : values) {
                const float base = reference->GetBaseActorValue(*info);
                if (common::fEqual(base, 0.0f)) {
                    continue;
                }
                resource = true;
                damaged = damaged || !common::fEqual(reference->GetActorValue(*info), base);
            }
            if (resource) {
                resources.push_back({ .reference = std::move(reference), .damaged = damaged });
            }
        }
        return resources;
    }

    /**
     * For devbench's `workshops`: the settlement the player is in, its workshop, build size, happiness and resource
     * objects, each its form, name and whether damaged; null outside a settlement.
     */
    json readWorkshops()
    {
        const auto workshop = settlementWorkshop();
        if (!workshop) {
            return { { "settlement", nullptr }, { "loaded", loadedPlayer() != nullptr } };
        }
        json resources = json::array();
        int damaged = 0;
        for (const auto& [reference, isDamaged] : workshopResources(*workshop)) {
            damaged += isDamaged ? 1 : 0;
            resources.push_back({ { "formId", std::format("{:08X}", reference->GetFormID()) },
                { "name", items::gameTextToUtf8(RE::TESFullName::GetFullName(*reference->GetObjectReference(), false)) },
                { "damaged", isDamaged } });
        }
        return { { "settlement", settlementName(*workshop) },
            { "workshop", std::format("{:08X}", workshop->GetFormID()) },
            { "buildSize",
                { { "triangles", actorValue(*workshop, WORKSHOP_MAX_TRIANGLES, false) },
                    { "trianglesBase", actorValue(*workshop, WORKSHOP_MAX_TRIANGLES, true) },
                    { "draws", actorValue(*workshop, WORKSHOP_MAX_DRAWS, false) },
                    { "drawsBase", actorValue(*workshop, WORKSHOP_MAX_DRAWS, true) } } },
            { "happiness", actorValue(*workshop, WORKSHOP_HAPPINESS, false) },
            { "resources", resources.size() },
            { "damaged", damaged },
            { "resourceObjects", resources },
            { "resourceValues", resourceActorValues().size() } };
    }
}

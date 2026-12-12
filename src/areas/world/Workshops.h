#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace cheats_tools::areas::world
{
    /**
     * A resource object of a settlement's workshop: its reference, and whether one of its resource values is below its
     * base, as Papyrus GetWorkshopResourceObjects' "damaged" option finds it.
     */
    struct WorkshopResource
    {
        RE::NiPointer<RE::TESObjectREFR> reference;
        bool damaged = false;
    };

    [[nodiscard]] RE::TESObjectREFR* settlementWorkshop();
    [[nodiscard]] std::string settlementName(RE::TESObjectREFR& workshop);
    [[nodiscard]] std::vector<WorkshopResource> workshopResources(RE::TESObjectREFR& workshop);
    nlohmann::json readWorkshops();
}

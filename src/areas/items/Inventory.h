#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace cheats_tools::areas::items
{
    /**
     * When a run last asked the game to draw the held weapon again after a re-equip, and how many times.
     */
    struct DrawAsk
    {
        std::optional<std::chrono::steady_clock::time_point> at;
        int asks = 0;
    };

    /**
     * The weapon a re-equip acted on: its name, and whether it was drawn before, so it is drawn again.
     */
    struct Reequipped
    {
        std::string name;
        bool drawn = false;
    };

    /**
     * What an add gave: how many of the item the player has then, and the ammo that came with a weapon.
     */
    struct Added
    {
        std::uint32_t have = 0;
        std::string ammoName;
        int ammoCount = 0;
        int magazine = 0;
    };

    std::string itemName(const RE::TESForm& form);
    std::uint32_t addToPlayer(RE::PlayerCharacter& player, RE::TESBoundObject& object, std::uint32_t count);
    Added addItem(RE::PlayerCharacter& player, RE::TESBoundObject& object, std::uint32_t count);
    std::pair<RE::TESAmmo*, int> weaponAmmo(const RE::TESObjectWEAP& weapon, const RE::TBO_InstanceData* instance);
    int roundsOf(const RE::TESAmmo& ammo, int magazine, int magazines);
    std::optional<std::uint32_t> equippedStack(RE::PlayerCharacter& player, const RE::TESBoundObject& object);
    bool equipAgain(RE::PlayerCharacter& player, RE::TESBoundObject& object);
    std::optional<Reequipped> reequipHeldWeapon(RE::PlayerCharacter& player);
    bool drawnAgain(bool wasDrawn, const std::string& name, DrawAsk& ask);
}

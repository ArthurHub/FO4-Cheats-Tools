#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/game/SaveHolds.h"

namespace cheats_tools::areas::actors
{
    inline constexpr auto COMPANION_INFINITE_AMMO = "companion.infiniteAmmo";
    inline constexpr auto COMPANION_INFINITE_CARRY_WEIGHT = "companion.infiniteCarryWeight";
    inline constexpr auto COMPANION_POWER_ARMOR_NEVER_BREAKS = "companion.powerArmorNeverBreaks";
    inline constexpr auto COMPANION_NEXT_AFFINITY = "companion.nextAffinity";
    inline constexpr auto COMPANION_MAKE_FRIENDLY = "companion.makeFriendly";
    inline constexpr auto ACTOR_BRING = "actor.bring";
    inline constexpr auto ACTOR_GO_TO = "actor.goTo";

    // the companion's cheats, in the order Your companion lists them
    inline constexpr std::array<const char*, 3> COMPANION_CHEATS{ COMPANION_INFINITE_AMMO, COMPANION_INFINITE_CARRY_WEIGHT, COMPANION_POWER_ARMOR_NEVER_BREAKS };

    /**
     * The faction that tracks crimes against a companion, as the page shows it: its name (else its editor ID), empty for
     * none, and whether it holds the player an enemy, as the player's assault on the companion makes it.
     */
    struct CrimeFaction
    {
        std::string name;
        bool playerEnemy = false;
    };

    /**
     * The actor Your companion acts on, as the page shows it: its reference, its name, its affinity and the help
     * line's text of it, whether its next affinity talk can be unlocked, whether it is hostile to the player, and its
     * crime faction.
     */
    struct YourCompanion
    {
        actions::FormRef actor;
        std::string name;
        std::string affinity;
        bool canUnlock = false;
        bool hostile = false;
        CrimeFaction crimeFaction;
    };

    /**
     * A companion of the list as the page shows it: its name and reference, whether it is with the player, whether it is
     * hostile to the player and its crime faction, and why Bring and Go cannot run where they cannot (dead, disabled),
     * empty where they can.
     */
    struct CompanionLine
    {
        std::string name;
        actions::FormRef actor;
        bool withYou = false;
        bool hostile = false;
        CrimeFaction crimeFaction;
        std::string why;
    };

    /**
     * The list of companions as the page shows it: those of loaded plugins, how many entries it leaves out for a plugin
     * not loaded, and the file's error where it is not TOML.
     */
    struct CompanionList
    {
        std::vector<CompanionLine> companions;
        int notLoaded = 0;
        std::string error;
    };

    void registerCompanionActions(actions::ActionRegistry& registry, const std::filesystem::path& companionsFile, f4cf::game::SaveHolds& holds);
    actions::ActionResult bringActor(RE::Actor& actor);
    std::string withYouText();
    bool actsOnTarget();
    void setActsOnTarget(bool on);
    std::optional<YourCompanion> yourCompanion();
    bool companionCheatOn(const std::string& actionId, const actions::FormRef& actor);
    CompanionList companionList();
    void reloadCompanions();
    void onCompanionsSessionLoaded();
    nlohmann::json readCompanionsQuery();
}

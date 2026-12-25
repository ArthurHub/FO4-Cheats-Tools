#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ActionRegistry.h"
#include "actors/SpawnRegistry.h"
#include "core/game/HeldSettings.h"
#include "core/game/SaveHolds.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actions
{
    // how many runs the front page's Recent lists
    inline constexpr std::size_t MAX_RECENT = 3;

    // turns on again the switches a load turned off, which the front page offers; the switches' own runs are what changes
    inline constexpr auto TURN_BACK_ON = "session.turnBackOn";

    /**
     * What the mod changed in this session: the temporary actions the mod turned on, which the front page lists and
     * Reset puts back, the game settings it holds, which their cheat or a load puts back, the cheats' holds on what the
     * game saves, which a load ends, and what it spawned, which Remove spawned takes away. Scoped to the mod's own runs, and emptied when the session ends (a save load or a new
     * game), but for a checkpoint the mod loaded, which keeps what was on, the settings and the recent runs. What any
     * other save's load turned off is offered to be turned on again. It also
     * knows whether the mod is in use in the session (inUse), which the mod's work each frame waits for.
     */
    class SessionTracker
    {
    public:
        /**
         * The result of turning one action off.
         */
        struct ResetEntry
        {
            std::string id;
            ActionResult result;
        };

        /**
         * A run of an action `canBeRecent` allows, whatever ran it and whatever its result: its id, its parameters as it
         * ran with them but its targets, what its `describe` named them (empty for none), its result, and a number that
         * grows with each, so the panel sees a new one.
         */
        struct RecentRun
        {
            std::string action;
            ParamValues params;
            std::string name;
            ActionResult result;
            std::uint64_t serial = 0;
        };

        // the holds and the held settings are the framework's, which keeps them up each frame and around a save; a test gives
        // its own
        explicit SessionTracker(ActionRegistry& registry, f4cf::game::SaveHolds& holds = f4cf::game::saveHolds(), f4cf::game::HeldSettings& settings = f4cf::game::heldSettings());
        // the registry's listener holds this tracker's address
        SessionTracker(const SessionTracker&) = delete;
        SessionTracker& operator=(const SessionTracker&) = delete;

        [[nodiscard]] std::vector<const Action*> onActions() const;
        ActionResult turnOff(std::string_view id);
        std::vector<ResetEntry> resetAll();
        void clear();
        void clearForLoad();
        [[nodiscard]] std::vector<std::string> offered() const;
        std::vector<ResetEntry> turnOffered();
        std::vector<std::string> keepForOwnLoad();
        std::vector<ResetEntry> turnBackOn(const std::vector<std::string>& ids);

        void markUsed()
        {
            _used = true;
        }

        [[nodiscard]] bool inUse() const;

        // the last runs, the latest first, one for each action and its parameters
        [[nodiscard]] const std::vector<RecentRun>& recent() const
        {
            return _recent;
        }

        [[nodiscard]] f4cf::game::HeldSettings& settings()
        {
            return _settings;
        }

        [[nodiscard]] f4cf::game::SaveHolds& holds()
        {
            return _holds;
        }

        [[nodiscard]] actors::SpawnRegistry& spawns()
        {
            return _spawns;
        }

    private:
        [[nodiscard]] std::vector<std::string> switchesOn() const;
        void onRun(const Action& action, const Params& params, const ActionResult& result);

        ActionRegistry& _registry;
        f4cf::game::SaveHolds& _holds;
        f4cf::game::HeldSettings& _settings;
        // the ids the mod turned on, in that order
        std::vector<std::string> _turnedOn;
        // the switches the last load turned off, until they are turned on again
        std::vector<std::string> _offered;
        // each switch's parameters as it was last turned on, by id, which a load does not clear: it comes back with them
        std::map<std::string, ParamValues, std::less<>> _lastOn;
        actors::SpawnRegistry _spawns;
        std::vector<RecentRun> _recent;
        std::uint64_t _lastSerial = 0;
        // whether the panel opened or an action ran in this session, which the mod's frame work waits for
        bool _used = false;
    };
}

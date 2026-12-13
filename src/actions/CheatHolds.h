#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actions
{
    /**
     * What a cheat gives for a hold: how its change is made in the game and how it is taken back. No step turns a hold
     * on or off, as the holds are being walked while it runs.
     */
    struct HoldSteps
    {
        // makes the change; false where it could not be made now (no player loaded, the actor gone), so there is
        // nothing to put back
        std::function<bool()> apply;
        // takes the change back, called only for one that was made
        std::function<void()> putBack;
        // after a load, in place of putBack and whether the change was made or not: where a load needs another rule,
        // as a global the load gave no value of its own, or the cheat keeps a state of its own to clear
        std::function<void()> afterLoad;
        // each frame while the change is made: for a change whose target moves, as the weapon in hand
        std::function<void()> keep;
    };

    /**
     * The holds of the cheats: the changes a cheat keeps on something the game saves (a global, a keyword on an actor,
     * a weapon's data) while it is on. Each is taken back before a save is written, so the save keeps nothing of the
     * cheat, made again after it, and taken back for good when a save loads, as a load starts with the cheats off. The
     * session tracker owns the holds and tells them of a load; the mod tells them of a save.
     */
    class CheatHolds
    {
    public:
        void hold(const std::string& name, HoldSteps steps);
        void release(std::string_view name);
        void gameSaving();
        void gameSaved();
        void sessionLoaded();
        void keep();

        [[nodiscard]] bool isOn(const std::string_view name) const
        {
            return _holds.contains(name);
        }

        [[nodiscard]] bool isApplied(std::string_view name) const;

        // between a save's start and the frame after it is written: no hold's change is in the game
        [[nodiscard]] bool saving() const
        {
            return _saving;
        }

    private:
        struct Hold
        {
            HoldSteps steps;
            bool applied = false;
        };

        static void apply(Hold& hold);
        static void putBack(Hold& hold);

        std::map<std::string, Hold, std::less<>> _holds;
        bool _saving = false;
    };
}

#include "CheatHolds.h"

#include <utility>

namespace cheats_tools::actions
{
    /**
     * Turns a hold on and makes its change, but while a save is being written, when it is made after the save. One
     * already on is released first, so its change is taken back by the steps that made it: a hold given again changes
     * what it holds, as a companion's cheat moved to another actor.
     */
    void CheatHolds::hold(const std::string& name, HoldSteps steps)
    {
        release(name);
        auto& held = _holds[name];
        held.steps = std::move(steps);
        if (!_saving) {
            apply(held);
        }
    }

    /**
     * Turns a hold off: its change is taken back where it was made, and the hold forgotten. One that is not on is left
     * as it is.
     */
    void CheatHolds::release(const std::string_view name)
    {
        const auto found = _holds.find(name);
        if (found == _holds.end()) {
            return;
        }
        auto held = std::move(found->second);
        _holds.erase(found);
        putBack(held);
    }

    /**
     * A save starts: every change is taken back, so the save keeps nothing of the cheats, and none is made until the
     * save is written. The holds stay on.
     */
    void CheatHolds::gameSaving()
    {
        _saving = true;
        for (auto& [name, held] : _holds) {
            putBack(held);
        }
    }

    /**
     * The save is written: every hold that is on has its change made again, one turned on during the save for the
     * first time.
     */
    void CheatHolds::gameSaved()
    {
        _saving = false;
        for (auto& [name, held] : _holds) {
            if (!held.applied) {
                apply(held);
            }
        }
    }

    /**
     * A save loaded or a new game started: every hold is off. Each runs its `afterLoad`, or without one has its change
     * taken back where it was made, as what a hold changed may stay in memory across a load. The holds are taken out
     * first, so a step that asks about a hold finds it off.
     */
    void CheatHolds::sessionLoaded()
    {
        _saving = false;
        auto holds = std::exchange(_holds, {});
        for (auto& [name, held] : holds) {
            if (held.steps.afterLoad) {
                held.steps.afterLoad();
            } else {
                putBack(held);
            }
        }
    }

    /**
     * Each frame: runs the `keep` of every hold whose change is made, so none runs while a save is being written.
     */
    void CheatHolds::keep()
    {
        for (auto& [name, held] : _holds) {
            if (held.applied && held.steps.keep) {
                held.steps.keep();
            }
        }
    }

    /**
     * Whether a hold's change is in the game now: on, made, and no save being written.
     */
    bool CheatHolds::isApplied(const std::string_view name) const
    {
        const auto found = _holds.find(name);
        return found != _holds.end() && found->second.applied;
    }

    void CheatHolds::apply(Hold& hold)
    {
        hold.applied = hold.steps.apply && hold.steps.apply();
    }

    void CheatHolds::putBack(Hold& hold)
    {
        if (hold.applied && hold.steps.putBack) {
            hold.steps.putBack();
        }
        hold.applied = false;
    }
}

#include "SessionTracker.h"

#include <algorithm>
#include <exception>
#include <format>

namespace cheats_tools::actions
{
    /**
     * Follows every run of the registry, which must not run after the tracker is gone.
     */
    SessionTracker::SessionTracker(ActionRegistry& registry, f4cf::game::SaveHolds& holds, f4cf::game::HeldSettings& settings)
        : _registry(registry),
          _holds(holds),
          _settings(settings)
    {
        _registry.addRunListener([this](const Action& action, const Params& params, const ActionResult& result) {
            onRun(action, params, result);
        });
    }

    /**
     * The temporary actions the mod turned on that are still on, as the game has it now, in the order turned on. One
     * turned off by other means, as the console, is no longer listed.
     */
    std::vector<const Action*> SessionTracker::onActions() const
    {
        std::vector<const Action*> list;
        for (const auto& id : _turnedOn) {
            const auto action = _registry.find(id);
            if (action && action->isOn()) {
                list.push_back(action);
            }
        }
        return list;
    }

    /**
     * Turns off one action the mod turned on, as its row on the front page does. One that is not listed is refused;
     * one that is still on afterwards stays listed.
     */
    ActionResult SessionTracker::turnOff(const std::string_view id)
    {
        const auto action = _registry.find(id);
        if (!action || std::ranges::find(_turnedOn, id) == _turnedOn.end() || !action->isOn()) {
            return ActionResult::refused(std::format("Not turned off: {} is not on.", id));
        }
        ActionResult result;
        try {
            result = action->turnOff();
        } catch (const std::exception& e) {
            result = ActionResult::failed(std::format("Failed: {}", e.what()));
        }
        if (!action->isOn()) {
            std::erase(_turnedOn, action->id);
        }
        return result;
    }

    /**
     * Turns off every action that is on, and tells how each went. One that is still on afterwards stays listed; one
     * already off by other means is dropped without a run.
     */
    std::vector<SessionTracker::ResetEntry> SessionTracker::resetAll()
    {
        std::vector<ResetEntry> entries;
        for (const auto action : onActions()) {
            ActionResult result;
            try {
                result = action->turnOff();
            } catch (const std::exception& e) {
                result = ActionResult::failed(std::format("Failed: {}", e.what()));
            }
            entries.push_back({ .id = action->id, .result = std::move(result) });
        }
        std::erase_if(_turnedOn, [this](const std::string& id) {
            const auto action = _registry.find(id);
            return !action || !action->isOn();
        });
        return entries;
    }

    /**
     * Forgets what was tracked, as the session ends: a load starts with the mod's cheats off and no recent runs,
     * every setting the mod held is put back, as the game does not save settings, and every hold of a cheat ends. With
     * nothing left on, the mod is no longer in use until the panel opens or an action runs again.
     */
    void SessionTracker::clear()
    {
        _used = false;
        _turnedOn.clear();
        _settings.putBackAll();
        _holds.endAll();
        _spawns.clear();
        _recent.clear();
        _offered.clear();
    }

    /**
     * Ends the session for a load the mod did not start: as clear, but the switches that were on are offered to be
     * turned on again. With none on, what an earlier load turned off stays offered, as a player may die twice in a row.
     */
    void SessionTracker::clearForLoad()
    {
        auto offer = switchesOn();
        if (offer.empty()) {
            offer = std::move(_offered);
        }
        clear();
        _offered = std::move(offer);
    }

    /**
     * The switches a load turned off that are still off, in the order they were turned on.
     */
    std::vector<std::string> SessionTracker::offered() const
    {
        std::vector<std::string> ids;
        for (const auto& id : _offered) {
            const auto action = _registry.find(id);
            if (action && !action->isOn()) {
                ids.push_back(id);
            }
        }
        return ids;
    }

    /**
     * Turns on again each switch offered, and tells how each went. Once one is on they are offered no more.
     */
    std::vector<SessionTracker::ResetEntry> SessionTracker::turnOffered()
    {
        auto entries = turnBackOn(offered());
        if (std::ranges::any_of(entries, [](const ResetEntry& entry) {
                return entry.result.isDone();
            })) {
            _offered.clear();
        }
        return entries;
    }

    /**
     * The switches the mod turned on that are still on; a temporary value (game speed) is none.
     */
    std::vector<std::string> SessionTracker::switchesOn() const
    {
        std::vector<std::string> ids;
        for (const auto action : onActions()) {
            if (isSwitch(*action)) {
                ids.push_back(action->id);
            }
        }
        return ids;
    }

    /**
     * Ends the session for a load the mod started, a checkpoint: the player asked for that load, so the switches that
     * were on are to be turned on again, and the held settings and the recent runs stay. A temporary value (game speed)
     * ends with the load, as at any other. The spawns go, as the save has them as its own, and the cheats' holds end,
     * after what is on is read, as turnBackOn makes them again. Answers the switches that were on, in the order turned
     * on, for turnBackOn once the save has loaded.
     */
    std::vector<std::string> SessionTracker::keepForOwnLoad()
    {
        auto ids = switchesOn();
        _turnedOn.clear();
        _holds.endAll();
        _spawns.clear();
        return ids;
    }

    /**
     * After a load: turns each switch on again, in order, through the registry with what it was last turned on with, as
     * the companion a cheat was on, so it is listed again; tells how each went. One not turned on before is given only
     * its `on`. The settings held are still held.
     */
    std::vector<SessionTracker::ResetEntry> SessionTracker::turnBackOn(const std::vector<std::string>& ids)
    {
        std::vector<ResetEntry> entries;
        for (const auto& id : ids) {
            const auto last = _lastOn.find(id);
            // a copy, as the run writes it again
            const auto params = last != _lastOn.end() ? last->second : ParamValues{ { ON_PARAM, Value(true) } };
            entries.push_back({ .id = id, .result = _registry.run(id, params) });
        }
        return entries;
    }

    /**
     * Whether the mod is in use in this session, so its work each frame runs: from the panel's first open (markUsed)
     * or the first run that reached a handler, from the panel, a favorite or devbench, and while a run is pending; until
     * a load the mod did not start clears the session. A checkpoint the mod loaded keeps it in use.
     */
    bool SessionTracker::inUse() const
    {
        return _used || _registry.pending().has_value();
    }

    /**
     * Keeps a run at the head of the recent ones where `canBeRecent` allows it, refused or failed too, so it can be tried
     * again, in place of one of the same action and parameters; its targets are left out as a favorite leaves them, so it
     * acts on their default. Records a temporary action a run left on, keeping its place if it was on already, and drops one a run left off. Any run
     * puts the mod in use.
     */
    void SessionTracker::onRun(const Action& action, const Params& params, const ActionResult& result)
    {
        _used = true;
        if (canBeRecent(action)) {
            RecentRun run{ .action = action.id,
                .params = withoutTargets(action, params.values()),
                .name = action.describe ? action.describe(params) : std::string(),
                .result = result,
                .serial = ++_lastSerial };
            std::erase_if(_recent, [&run](const RecentRun& other) {
                return other.action == run.action && sameParams(other.params, run.params);
            });
            _recent.insert(_recent.begin(), std::move(run));
            if (_recent.size() > MAX_RECENT) {
                _recent.pop_back();
            }
        }
        if (action.actionClass != ActionClass::Temporary || !result.isDone()) {
            return;
        }
        const bool on = action.isOn();
        if (on && isSwitch(action)) {
            _lastOn.insert_or_assign(action.id, params.values());
        }
        if (!on) {
            std::erase(_turnedOn, action.id);
        } else if (std::ranges::find(_turnedOn, action.id) == _turnedOn.end()) {
            _turnedOn.push_back(action.id);
            std::erase(_offered, action.id);
        }
    }
}

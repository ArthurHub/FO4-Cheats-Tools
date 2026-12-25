#include "ActionRegistry.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <type_traits>
#include <variant>

namespace cheats_tools::actions
{
    namespace
    {
        static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ParamType::Bool), Value>, bool>);
        static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ParamType::Int), Value>, int>);
        static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ParamType::Float), Value>, float>);
        static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ParamType::String), Value>, std::string>);
        static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ParamType::Form), Value>, FormRef>);

        /**
         * Whether two floats are the same number as a parameter: within a part in ten thousand of the larger, as a value
         * read back from the file with its decimals is not exactly the one written.
         */
        bool sameFloat(const float a, const float b)
        {
            return std::abs(a - b) <= 1e-4f * (std::max)({ 1.0f, std::abs(a), std::abs(b) });
        }

        /**
         * Whether two parameter values are the same: of the same type and equal, a float within sameFloat.
         */
        bool sameValue(const Value& a, const Value& b)
        {
            if (a.index() != b.index()) {
                return false;
            }
            if (const auto x = std::get_if<float>(&a)) {
                return sameFloat(*x, std::get<float>(b));
            }
            return a == b;
        }

        bool isOfType(const Value& value, const ParamType type)
        {
            return value.index() == static_cast<std::size_t>(type);
        }

        const char* typeName(const ParamType type)
        {
            switch (type) {
            case ParamType::Bool:
                return "true or false";
            case ParamType::Int:
                return "a whole number";
            case ParamType::Float:
                return "a number";
            case ParamType::String:
                return "a text";
            case ParamType::Form:
                return "a form";
            }
            return "?";
        }

        /**
         * The given value as the parameter's type: as it is, or a whole number widened to a float, which devbench's JSON
         * cannot tell apart. Empty when it is of another type.
         */
        std::optional<Value> toParamType(const Value& given, const ParamType type)
        {
            if (isOfType(given, type)) {
                return given;
            }
            if (type == ParamType::Float && std::holds_alternative<int>(given)) {
                return Value(static_cast<float>(std::get<int>(given)));
            }
            return std::nullopt;
        }

        /**
         * Checks the given parameters against the action's and fills in the defaults: the handler's parameters, or why
         * not, naming the first that is unknown, missing or of another type.
         */
        std::variant<Params, std::string> checkParams(const Action& action, const ParamValues& given)
        {
            for (const auto& name : given | std::views::keys) {
                if (std::ranges::none_of(action.params, [&](const ParamDef& def) {
                        return def.name == name;
                    })) {
                    return std::format("{} has no parameter {}.", action.id, name);
                }
            }
            ParamValues values;
            for (const auto& def : action.params) {
                const auto it = given.find(def.name);
                if (it == given.end()) {
                    if (!def.defaultValue) {
                        return std::format("{} needs {}.", action.id, def.name);
                    }
                    values.emplace(def.name, *def.defaultValue);
                    continue;
                }
                auto value = toParamType(it->second, def.type);
                if (!value) {
                    return std::format("{} of {} must be {}.", def.name, action.id, typeName(def.type));
                }
                values.emplace(def.name, std::move(*value));
            }
            return Params(std::move(values));
        }
    }

    /**
     * Whether the action is a switch: a temporary action that takes `on`, as against a temporary value (game speed),
     * which reads its value and takes `value`, and is on while it is not the game's own, and one on while it lasts (a sound
     * that plays).
     */
    bool isSwitch(const Action& action)
    {
        return action.actionClass == ActionClass::Temporary && action.isOn && !action.readValue && std::ranges::contains(action.params, ON_PARAM, &ParamDef::name);
    }

    /**
     * Whether a favorite can keep the action: not a value, which the player sets once and it stays, nor a destructive
     * action, nor one that is not `favorite` (a Remove, the favorites' own). The star and `favorites.add` both ask.
     */
    bool canFavorite(const Action& action)
    {
        return action.favorite && !action.readValue && action.actionClass != ActionClass::Destructive;
    }

    /**
     * Whether a run of the action is listed in the front page's Recent: one a favorite can keep that is persistent (an
     * add, a spawn, a Go, a Set) and `recent`, so turning a cheat on or setting a value takes no place there.
     */
    bool canBeRecent(const Action& action)
    {
        return canFavorite(action) && action.actionClass == ActionClass::Persistent && action.recent;
    }

    /**
     * Whether two runs' parameters are the same: the same names, each the same value, a float within a part in ten
     * thousand. Both are as a run gets them, the defaults filled in, so a default left out matches one given.
     */
    bool sameParams(const ParamValues& a, const ParamValues& b)
    {
        return a.size() == b.size() && std::ranges::all_of(a, [&b](const auto& entry) {
            const auto it = b.find(entry.first);
            return it != b.end() && sameValue(entry.second, it->second);
        });
    }

    /**
     * Why a row of the action cannot run now, by the action's own check with no parameters given: asked of a switch,
     * and of an action a row runs with nothing of its own but an amount and a destructive one's confirmation, as the
     * check of any other needs what its row picks. Empty where it can run, or is not asked.
     */
    std::string whyNotAsRow(const Action& action)
    {
        if (!action.check) {
            return {};
        }
        const bool aSwitch = isSwitch(action);
        const bool rowGivesAll = std::ranges::all_of(action.params, [](const ParamDef& param) {
            return param.name == CONFIRM_PARAM || param.name == COUNT_PARAM;
        });
        return aSwitch || rowGivesAll ? action.check(Params{}) : std::string();
    }

    /**
     * The parameters given without the action's targets, as a favorite and a recent run keep them.
     */
    ParamValues withoutTargets(const Action& action, ParamValues values)
    {
        for (const auto& param : action.params) {
            if (param.target) {
                values.erase(param.name);
            }
        }
        return values;
    }

    /**
     * Registers an action, at load. A bad definition is a bug in the mod, so it throws: an empty or taken id, no
     * handler, a temporary action that cannot tell it is on or turn itself off, or a parameter's name taken or its
     * default of another type. A destructive action gets `confirm`, false by default.
     */
    void ActionRegistry::add(Action action)
    {
        if (action.id.empty() || !action.run) {
            throw std::invalid_argument(std::format("action '{}': needs an id and a handler", action.id));
        }
        if (find(action.id)) {
            throw std::invalid_argument(std::format("action '{}': the id is taken", action.id));
        }
        if (action.actionClass == ActionClass::Temporary && (!action.isOn || !action.turnOff)) {
            throw std::invalid_argument(std::format("action '{}': a temporary action needs isOn and turnOff", action.id));
        }
        if (action.actionClass == ActionClass::Destructive) {
            action.params.push_back({ .name = CONFIRM_PARAM, .type = ParamType::Bool, .defaultValue = Value(false) });
        }
        for (auto it = action.params.begin(); it != action.params.end(); ++it) {
            if (std::any_of(action.params.begin(), it, [&](const ParamDef& def) {
                    return def.name == it->name;
                })) {
                throw std::invalid_argument(std::format("action '{}': parameter '{}' is defined twice", action.id, it->name));
            }
            if (it->defaultValue && !isOfType(*it->defaultValue, it->type)) {
                throw std::invalid_argument(std::format("action '{}': the default of '{}' is not {}", action.id, it->name, typeName(it->type)));
            }
        }
        _actions.push_back(std::make_unique<Action>(std::move(action)));
    }

    /**
     * The action of the id, or null when there is none.
     */
    const Action* ActionRegistry::find(const std::string_view id) const
    {
        const auto it = std::ranges::find_if(_actions, [id](const auto& action) {
            return action->id == id;
        });
        return it != _actions.end() ? it->get() : nullptr;
    }

    /**
     * Every action, in the order registered.
     */
    std::vector<const Action*> ActionRegistry::actions() const
    {
        std::vector<const Action*> list;
        list.reserve(_actions.size());
        for (const auto& action : _actions) {
            list.push_back(action.get());
        }
        return list;
    }

    /**
     * The given parameters checked against the action of the id with the defaults filled in, as a run would get them, or
     * why not: no such action, or the parameter that is unknown, missing or of another type.
     */
    std::variant<Params, std::string> ActionRegistry::paramsFor(const std::string_view id, const ParamValues& given) const
    {
        const auto action = find(id);
        if (!action) {
            return std::format("There is no action {} in this version of the mod.", id);
        }
        return checkParams(*action, given);
    }

    /**
     * The parameters a favorite of the action keeps of those given: checked, with the defaults filled in, a switch's
     * `on` left out, as its favorite is its switch, and its targets left out, as a favorite acts on their default; or
     * why not.
     */
    std::variant<ParamValues, std::string> ActionRegistry::favoriteParams(const std::string_view id, ParamValues given) const
    {
        const auto action = find(id);
        const bool aSwitch = action && isSwitch(*action);
        if (aSwitch) {
            given.insert_or_assign(ON_PARAM, Value(true));
        }
        auto checked = paramsFor(id, given);
        if (const auto why = std::get_if<std::string>(&checked)) {
            return std::move(*why);
        }
        auto values = std::get<Params>(checked).values();
        if (aSwitch) {
            values.erase(ON_PARAM);
        }
        return action ? withoutTargets(*action, std::move(values)) : values;
    }

    /**
     * Why a run of the action of the id with these parameters cannot run now, as a favorite or Recent would: no such
     * action or bad parameters, a form not in the game (the form check, naming its plugin; an empty form, a target's
     * default, names none), or the action's own check. A switch's favorite has no `on`, so it is checked as turned on.
     * Empty where it can run.
     */
    std::string ActionRegistry::whyNot(const std::string_view id, const ParamValues& given) const
    {
        const auto found = find(id);
        auto withOn = given;
        if (found && isSwitch(*found)) {
            withOn.try_emplace(ON_PARAM, Value(true));
        }
        auto checked = paramsFor(id, withOn);
        if (const auto why = std::get_if<std::string>(&checked)) {
            return std::move(*why);
        }
        const auto& params = std::get<Params>(checked);
        if (_formCheck) {
            for (const auto& value : params.values() | std::views::values) {
                if (const auto form = std::get_if<FormRef>(&value); form && !form->plugin.empty()) {
                    if (auto why = _formCheck(*form); !why.empty()) {
                        return why;
                    }
                }
            }
        }
        return found->check ? found->check(params) : std::string();
    }

    /**
     * Runs the action of the id with the given parameters, and tells the listeners. An unknown id or a bad parameter is
     * refused before the handler, as is a destructive action without `confirm`, and a run of an action that `pends`
     * while another waits. A handler that throws has failed, with what it threw as the message; one that answers
     * Pending waits for its save or the game, one at a time.
     */
    ActionResult ActionRegistry::run(const std::string_view id, const ParamValues& given)
    {
        const auto action = find(id);
        if (!action) {
            return ActionResult::refused(std::format("Not run: there is no action {}.", id));
        }
        auto checked = checkParams(*action, given);
        if (const auto why = std::get_if<std::string>(&checked)) {
            return ActionResult::refused("Not run: " + *why);
        }
        const auto& params = std::get<Params>(checked);

        const bool destructive = action->actionClass == ActionClass::Destructive;
        if (destructive && !params.getBool(CONFIRM_PARAM)) {
            return ActionResult::refused(std::format("Not run: {} is destructive, so it runs only with {}.", id, CONFIRM_PARAM));
        }
        if (action->pends && _waiting) {
            return ActionResult::refused(
                _waiting->poll ? std::format("Not run: waiting for {} to be done.", _waiting->action->id) : std::format("Not run: waiting for the save {}.", _waiting->save));
        }

        auto result = runChecked(*action, params);
        if (result.status == ResultStatus::Pending) {
            const bool onSave = !result.awaitedSave.empty() && result.onSaved;
            if (!action->pends || (!onSave && !result.poll)) {
                result = ActionResult::failed(std::format("Failed: {} answered pending with nothing to wait for.", id));
            } else if (onSave) {
                _waiting = Waiting{ .action = action, .params = params, .save = result.awaitedSave, .onSaved = result.onSaved, .since = _clock() };
            } else {
                _waiting = Waiting{ .action = action, .params = params, .since = _clock(), .poll = result.poll, .timeout = result.timeout, .timedOut = result.timedOut };
            }
        }
        tell(*action, params, result);
        return result;
    }

    /**
     * The handler's result, or the failure it threw. An action whose own check says why it cannot run now is refused with
     * that, so its handler has only what the check does not cover to refuse; a switch is asked only as it is turned on.
     */
    ActionResult ActionRegistry::runChecked(const Action& action, const Params& params)
    {
        try {
            const bool turnsOff = isSwitch(action) && !params.getBool(ON_PARAM);
            if (auto why = action.check && !turnsOff ? action.check(params) : std::string(); !why.empty()) {
                return ActionResult::refused(std::move(why));
            }
            return action.run(params);
        } catch (const std::exception& e) {
            return ActionResult::failed(std::format("Failed: {}", e.what()));
        }
    }

    /**
     * The run waiting, if one does: the action that waits for its save or for the game, the save's name (empty for the
     * game) and since when.
     */
    std::optional<PendingRun> ActionRegistry::pending() const
    {
        if (!_waiting) {
            return std::nullopt;
        }
        return PendingRun{ .actionId = _waiting->action->id, .save = _waiting->save, .since = _waiting->since };
    }

    /**
     * The game saved: a run waiting for a save of that name ends with its result once saved. A save of another name is
     * not the one waited for. Answers the final result.
     */
    std::vector<FinishedRun> ActionRegistry::onGameSaved(const std::string_view name)
    {
        if (!_waiting || _waiting->poll || _waiting->save != name) {
            return {};
        }
        auto waiting = std::move(*_waiting);
        _waiting.reset();

        ActionResult saved;
        try {
            saved = waiting.onSaved();
        } catch (const std::exception& e) {
            saved = ActionResult::failed(std::format("Failed: {}", e.what()));
        }
        tell(*waiting.action, waiting.params, saved);
        return { { .actionId = waiting.action->id, .result = std::move(saved) } };
    }

    /**
     * Each frame: the run waiting for the game is asked whether it is done; a run that has waited for its save
     * SAVE_TIMEOUT or more fails.
     */
    std::vector<FinishedRun> ActionRegistry::update()
    {
        if (!_waiting) {
            return {};
        }
        if (_waiting->poll) {
            return pollWaiting();
        }
        if (_clock() - _waiting->since < SAVE_TIMEOUT) {
            return {};
        }
        return endWaiting(std::format("the save {} was not done within {} s", _waiting->save, SAVE_TIMEOUT.count()));
    }

    /**
     * Asks the game whether the run waiting for it is done, and ends the run with the poll's result once it has one, or
     * with the timed-out result once it has waited its timeout. A poll or a timed-out result that throws, or a poll that
     * answers Pending again, has failed.
     */
    std::vector<FinishedRun> ActionRegistry::pollWaiting()
    {
        const auto& waiting = *_waiting;
        std::optional<ActionResult> result;
        try {
            result = waiting.poll();
            if (!result && _clock() - waiting.since >= waiting.timeout) {
                result = waiting.timedOut ? waiting.timedOut()
                                          : ActionResult::failed(
                                                std::format("Failed: {} was not done within {:g} s.", waiting.action->id, std::chrono::duration<double>(waiting.timeout).count()));
            }
        } catch (const std::exception& e) {
            result = ActionResult::failed(std::format("Failed: {}", e.what()));
        }
        if (!result) {
            return {};
        }
        if (result->status == ResultStatus::Pending) {
            result = ActionResult::failed(std::format("Failed: {} answered pending again.", waiting.action->id));
        }
        return endPolled(std::move(*result));
    }

    /**
     * Ends the run waiting for the game with its final result, and tells the listeners.
     */
    std::vector<FinishedRun> ActionRegistry::endPolled(ActionResult result)
    {
        auto waiting = std::move(*_waiting);
        _waiting.reset();
        tell(*waiting.action, waiting.params, result);
        return { { .actionId = waiting.action->id, .result = std::move(result) } };
    }

    /**
     * A game was loaded: a run waiting for a save fails, as the save it waited for is of another game, and a run
     * waiting for the game fails, as that game is gone.
     */
    std::vector<FinishedRun> ActionRegistry::dropPending()
    {
        if (!_waiting) {
            return {};
        }
        if (_waiting->poll) {
            return endPolled(ActionResult::failed(std::format("Failed: a game was loaded before {} was done.", _waiting->action->id)));
        }
        return endWaiting(std::format("a game was loaded before the save {} was done", _waiting->save));
    }

    /**
     * Ends the run waiting for a save without the save: it fails, saying why. Answers its result.
     */
    std::vector<FinishedRun> ActionRegistry::endWaiting(const std::string& why)
    {
        auto waiting = std::move(*_waiting);
        _waiting.reset();

        auto result = ActionResult::failed(std::format("Failed: {}.", why));
        tell(*waiting.action, waiting.params, result);
        return { { .actionId = waiting.action->id, .result = std::move(result) } };
    }

    /**
     * Tells every listener of a run's result.
     */
    void ActionRegistry::tell(const Action& action, const Params& params, const ActionResult& result) const
    {
        for (const auto& listener : _listeners) {
            listener(action, params, result);
        }
    }

    /**
     * Adds a listener for every run that reaches a handler. It lives as long as the registry: whatever it holds must
     * not end before the registry's last run.
     */
    void ActionRegistry::addRunListener(RunListener listener)
    {
        _listeners.push_back(std::move(listener));
    }
}

#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Action.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actions
{
    // the parameter the registry adds to every destructive action, which runs only with it
    inline constexpr auto CONFIRM_PARAM = "confirm";
    // the parameters a row gives its action: a switch's state, an action row's amount, and a value row's value
    inline constexpr auto ON_PARAM = "on";
    inline constexpr auto COUNT_PARAM = "count";
    inline constexpr auto VALUE_PARAM = "value";

    // how long a pending run waits for its save before it fails
    inline constexpr std::chrono::seconds SAVE_TIMEOUT{ 20 };

    /**
     * The run waiting, as devbench's state tells it: the action that waits for its save or for the game, the save's name
     * (empty while it waits for the game), and since when it waits.
     */
    struct PendingRun
    {
        std::string actionId;
        std::string save;
        std::chrono::steady_clock::time_point since;
    };

    /**
     * The final result of a run that was pending, for the panel to show as a run's.
     */
    struct FinishedRun
    {
        std::string actionId;
        ActionResult result;
    };

    bool isSwitch(const Action& action);
    bool canFavorite(const Action& action);
    bool canBeRecent(const Action& action);
    std::string whyNotAsRow(const Action& action);
    ParamValues withoutTargets(const Action& action, ParamValues values);
    bool sameParams(const ParamValues& a, const ParamValues& b);

    /**
     * Every action of the mod, by id, in the order registered, and the one way to run them.
     * Game thread only: the handlers reach the game, so a run from another thread is queued to it first.
     */
    class ActionRegistry
    {
    public:
        /**
         * Told of every run that reached its handler, with the parameters it got and its result; a pending run's twice,
         * as it starts and as it ends.
         */
        using RunListener = std::function<void(const Action&, const Params&, const ActionResult&)>;
        using Clock = std::function<std::chrono::steady_clock::time_point()>;

        /**
         * Why a form of a run's parameters is not in the game now (its plugin not loaded, its record gone), empty where it is.
         */
        using FormCheck = std::function<std::string(const FormRef&)>;

        void add(Action action);
        [[nodiscard]] const Action* find(std::string_view id) const;
        [[nodiscard]] std::vector<const Action*> actions() const;
        ActionResult run(std::string_view id, const ParamValues& given = {});
        void addRunListener(RunListener listener);
        [[nodiscard]] std::variant<Params, std::string> paramsFor(std::string_view id, const ParamValues& given) const;
        [[nodiscard]] std::variant<ParamValues, std::string> favoriteParams(std::string_view id, ParamValues given) const;
        [[nodiscard]] std::string whyNot(std::string_view id, const ParamValues& given) const;

        void setFormCheck(FormCheck check)
        {
            _formCheck = std::move(check);
        }

        void setClock(Clock clock)
        {
            _clock = std::move(clock);
        }

        [[nodiscard]] std::optional<PendingRun> pending() const;
        std::vector<FinishedRun> onGameSaved(std::string_view name);
        std::vector<FinishedRun> update();
        std::vector<FinishedRun> dropPending();

    private:
        /**
         * A run that waits, its action and its parameters, for a save: its name and what its result is once the save
         * is done; or for the game: what asks it each frame, how long, and the result after that.
         */
        struct Waiting
        {
            const Action* action = nullptr;
            Params params;
            std::string save;
            std::function<ActionResult()> onSaved;
            std::chrono::steady_clock::time_point since;
            std::function<std::optional<ActionResult>()> poll;
            std::chrono::milliseconds timeout{ 0 };
            std::function<ActionResult()> timedOut;
        };

        ActionResult runChecked(const Action& action, const Params& params);
        std::vector<FinishedRun> pollWaiting();
        std::vector<FinishedRun> endPolled(ActionResult result);
        std::vector<FinishedRun> endWaiting(const std::string& why);
        void tell(const Action& action, const Params& params, const ActionResult& result) const;

        // owned one by one, so a pointer to an action stays valid as more are added
        std::vector<std::unique_ptr<Action>> _actions;
        std::vector<RunListener> _listeners;
        FormCheck _formCheck;
        Clock _clock = [] {
            return std::chrono::steady_clock::now();
        };
        std::optional<Waiting> _waiting;
    };
}

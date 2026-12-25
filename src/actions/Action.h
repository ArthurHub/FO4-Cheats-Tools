#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actions
{
    /**
     * How the panel treats an action (docs/adr/0002-operation-classes.md): what the front page lists, what Reset
     * puts back, and what asks for a confirmation first.
     */
    enum class ActionClass : std::uint8_t
    {
        ReadOnly,
        Temporary,
        Persistent,
        Destructive,
    };

    /**
     * A form by its plugin's file name and its form ID within that plugin, so it survives a load-order change.
     */
    struct FormRef
    {
        std::string plugin;
        std::uint32_t localId = 0;

        bool operator==(const FormRef&) const = default;
    };

    /**
     * A value an action takes as a parameter or gives back in its result's data.
     */
    using Value = std::variant<bool, int, float, std::string, FormRef>;

    /**
     * The type of a parameter: the index of its alternative in `Value`.
     */
    enum class ParamType : std::uint8_t
    {
        Bool,
        Int,
        Float,
        String,
        Form,
    };

    /**
     * A parameter an action takes. One with no default is required. A target is what a run acts on, as the item a page
     * has picked: a favorite and a recent run leave it out, so theirs runs with its default (the held weapon).
     */
    struct ParamDef
    {
        std::string name;
        ParamType type = ParamType::Int;
        std::optional<Value> defaultValue;
        bool target = false;
    };

    /**
     * The parameters given to a run, by name, before they are checked against the action's.
     */
    using ParamValues = std::map<std::string, Value>;

    /**
     * The parameters an action's handler gets: every one it defines, checked and of its type, the defaults filled in.
     * A getter of a name the action does not define, or of another type, throws: that is a bug in the action.
     */
    class Params
    {
    public:
        Params() = default;

        explicit Params(ParamValues values)
            : _values(std::move(values))
        {}

        [[nodiscard]] bool getBool(const std::string& name) const
        {
            return std::get<bool>(_values.at(name));
        }

        [[nodiscard]] int getInt(const std::string& name) const
        {
            return std::get<int>(_values.at(name));
        }

        [[nodiscard]] float getFloat(const std::string& name) const
        {
            return std::get<float>(_values.at(name));
        }

        [[nodiscard]] const std::string& getString(const std::string& name) const
        {
            return std::get<std::string>(_values.at(name));
        }

        [[nodiscard]] const FormRef& getForm(const std::string& name) const
        {
            return std::get<FormRef>(_values.at(name));
        }

        [[nodiscard]] const ParamValues& values() const
        {
            return _values;
        }

    private:
        ParamValues _values;
    };

    enum class ResultStatus : std::uint8_t
    {
        Done,
        Failed,
        Refused,
        Pending,
    };

    /**
     * What a run did. The message is the sentence the help line shows; the data are named values for devbench.
     * Failed is an error on the way; Refused is a run the action declined, as an unsafe target or a bad parameter.
     * Pending is a run the game finishes on a later frame, waiting for one of two things: a save, which the registry
     * ends once it is done, with the result `onSaved` gives then; or the game, which `poll` asks each frame from the
     * next one, until it answers a result or `timeout` passes, when the result is `timedOut`'s.
     */
    struct ActionResult
    {
        ResultStatus status = ResultStatus::Done;
        std::string message;
        std::vector<std::pair<std::string, Value>> data;

        // Pending on a save only: the name of the save waited for, and the result once it is done
        std::string awaitedSave;
        std::function<ActionResult()> onSaved;

        // Pending on the game only: the result once the game has done the run, none until then; how long to ask, and
        // the result after that (a generic failure without it)
        std::function<std::optional<ActionResult>()> poll;
        std::chrono::milliseconds timeout{ 0 };
        std::function<ActionResult()> timedOut;

        [[nodiscard]] bool isDone() const
        {
            return status == ResultStatus::Done;
        }

        static ActionResult done(std::string message)
        {
            return { .status = ResultStatus::Done, .message = std::move(message) };
        }

        static ActionResult failed(std::string message)
        {
            return { .status = ResultStatus::Failed, .message = std::move(message) };
        }

        static ActionResult refused(std::string message)
        {
            return { .status = ResultStatus::Refused, .message = std::move(message) };
        }

        static ActionResult pending(std::string message, std::string save, std::function<ActionResult()> onSaved)
        {
            return { .status = ResultStatus::Pending, .message = std::move(message), .awaitedSave = std::move(save), .onSaved = std::move(onSaved) };
        }

        static ActionResult pendingUntil(std::string message, std::function<std::optional<ActionResult>()> poll, const std::chrono::milliseconds timeout,
            std::function<ActionResult()> timedOut = {})
        {
            return { .status = ResultStatus::Pending, .message = std::move(message), .poll = std::move(poll), .timeout = timeout, .timedOut = std::move(timedOut) };
        }
    };

    /**
     * A value action's value as the game has it now, and how its row offers it: the slider's range and step, the
     * decimals and unit it is shown with, and a detail the help line tells after the row's help (a maximum, the game's
     * default). The range is the row's: the action may take a wider one. With `choices`, the row is a stepper over
     * their texts, each worth `min` and its place, as months 1 to 12, or a dropdown of them with `dropdown`, for a list
     * read better whole; with `stops`, a slider over those values only, as
     * round timescales. `text` writes a value's text in place of its decimals and unit, as a time "21:14". A value
     * not `enabled` is shown and not changed, as the difficulty in a Survival save.
     */
    struct ValueSpec
    {
        float value = 0.0f;
        float min = 0.0f;
        float max = 1.0f;
        float step = 1.0f;
        int decimals = 0;
        std::string unit;
        std::string detail;
        std::vector<std::string> choices;
        bool dropdown = false;
        std::vector<float> stops;
        std::function<std::string(float value)> text;
        bool enabled = true;
        // a setting on or off, drawn as a switch with no amber: its value 0 or 1, run with `value` 0 or 1
        bool toggle = false;
    };

    /**
     * What a destructive action's confirmation asks and says, where they name what the run picks ("Set stage 40 of The
     * Molecular Level?").
     */
    struct ConfirmTexts
    {
        std::string title;
        std::string text;
    };

    /**
     * An operation of the mod, registered once and run the same way from a row, a favorite, Recent and devbench.
     * Its id is dotted by area (`player.godMode`, `items.add`), and the panel's strings are found by it.
     * A temporary action also tells whether it is on, as the game has it now, and turns itself off for Reset. An
     * override, which holds the game's own choice off (a held weather), is released rather than turned off, and names
     * what it holds with `onName` for the front page ("Weather held: CommonwealthRadstorm").
     * One that answers Pending, until a save is done or the game has done the run, says so with `pends`: it runs only
     * while no other run waits.
     * A value action takes `value` and reads the game's with `readValue`, empty while there is none to show.
     * A favorite keeps an action with its parameters unless it is not `favorite` (a Remove, the favorites' own)
     * or `canFavorite` refuses it. `describe` names what its parameters pick ("Raider Waster, as foes"), empty to use
     * the action's own name, and `check` says why its parameters cannot run now (a bookmark gone), empty where they can: a
     * favorite and a row ask it to be shown as they are, and a run is refused with it before `run` is called.
     * A run of a persistent action a favorite can keep is listed in the front page's Recent, to run again in a press,
     * unless it is not `recent` (a save, a bookmark made, a perk's rank set as a value).
     * A run done of one that `minimizesPanel` (a move, a save loaded, a thing activated) minimizes the panel, from its row
     * or from anywhere else, so the player sees where it took them.
     * A destructive action's row opens the panel's confirmation first unless it does not `ask` (Remove every item),
     * which runs it at once, with `confirm`. Its confirmation's texts are its strings' unless `confirmTexts` makes
     * them from the run's parameters.
     */
    struct Action
    {
        std::string id;
        ActionClass actionClass = ActionClass::ReadOnly;
        std::vector<ParamDef> params;
        std::function<ActionResult(const Params&)> run;
        bool pends = false;
        bool favorite = true;
        bool recent = true;
        bool minimizesPanel = false;
        std::function<std::string(const Params&)> describe;
        std::function<std::string(const Params&)> check;

        // Temporary only
        std::function<bool()> isOn;
        std::function<ActionResult()> turnOff;
        std::function<std::string()> onName;
        bool isOverride = false;

        // Value only
        std::function<std::optional<ValueSpec>()> readValue;

        // Destructive only
        bool ask = true;
        std::function<ConfirmTexts(const Params&)> confirmTexts;
    };
}

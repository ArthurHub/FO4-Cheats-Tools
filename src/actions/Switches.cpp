#include "Switches.h"

#include <utility>

#include "ActionRegistry.h"

namespace cheats_tools::actions
{
    /**
     * The action of a switch: temporary, turned on and off by its `on`, and off by Reset.
     */
    Action switchAction(Switch made)
    {
        // on, it can be turned off whatever keeps it from being turned on
        const auto whyNot = [isOn = made.isOn, whyNotOn = made.whyNotOn] {
            return whyNotOn && !isOn() ? whyNotOn() : std::string();
        };
        Action action{ .id = std::move(made.id),
            .actionClass = ActionClass::Temporary,
            .params = { { .name = ON_PARAM, .type = ParamType::Bool } },
            .run =
                [turn = made.turn, whyNot](const Params& params) {
                    const bool on = params.getBool(ON_PARAM);
                    if (auto why = on ? whyNot() : std::string(); !why.empty()) {
                        return ActionResult::refused(std::move(why));
                    }
                    return turn(on);
                },
            .isOn = std::move(made.isOn),
            .turnOff =
                [turn = made.turn] {
                    return turn(false);
                },
            .onName = std::move(made.onName),
            .isOverride = made.isOverride };
        if (made.whyNotOn) {
            action.check = [whyNot](const Params&) {
                return whyNot();
            };
        }
        return action;
    }

    /**
     * That a switch was turned on or off, which devbench reads as `on`.
     */
    ActionResult switchResult(std::string message, const bool on)
    {
        auto result = ActionResult::done(std::move(message));
        result.data = { { ON_PARAM, on } };
        return result;
    }
}

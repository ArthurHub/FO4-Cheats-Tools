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
        Action action{ .id = std::move(made.id),
            .actionClass = ActionClass::Temporary,
            .params = { { .name = ON_PARAM, .type = ParamType::Bool } },
            .run =
                [turn = made.turn](const Params& params) {
                    return turn(params.getBool(ON_PARAM));
                },
            .isOn = std::move(made.isOn),
            .turnOff =
                [turn = made.turn] {
                    return turn(false);
                },
            .onName = std::move(made.onName),
            .isOverride = made.isOverride };
        if (made.whyNotOn) {
            // on, its row turns it off, whatever keeps it from being turned on
            action.check = [isOn = action.isOn, whyNotOn = std::move(made.whyNotOn)](const Params&) {
                return isOn() ? std::string() : whyNotOn();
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

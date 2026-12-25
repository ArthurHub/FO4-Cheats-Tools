#include "Values.h"

#include <utility>

#include "ActionRegistry.h"

namespace cheats_tools::actions
{
    /**
     * The action of a value: persistent, set by its `value`, and neither a favorite nor a recent run, as no value is. One
     * that Reset puts back is made temporary by its caller, which says when it is on and how it is turned off.
     */
    Action valueAction(ValueParts made)
    {
        Action action{ .id = std::move(made.id),
            .actionClass = ActionClass::Persistent,
            .params = { { .name = VALUE_PARAM, .type = made.type } },
            .run =
                [type = made.type, set = std::move(made.set), range = std::move(made.range), outOfRange = std::move(made.outOfRange)](const Params& params) {
                    const float value = type == ParamType::Int ? static_cast<float>(params.getInt(VALUE_PARAM)) : params.getFloat(VALUE_PARAM);
                    if (range) {
                        const auto takes = range();
                        // written so that no number is out of range too
                        if (!(value >= takes.least && value <= takes.most)) {
                            return outOfRange(takes);
                        }
                    }
                    return set(value);
                },
            .readValue = made.read };
        if (made.whyNotSet) {
            action.check = [whyNotSet = made.whyNotSet](const Params&) {
                return whyNotSet();
            };
            action.readValue = [read = std::move(made.read), whyNotSet = std::move(made.whyNotSet)] {
                auto spec = read();
                if (auto why = spec ? whyNotSet() : std::string(); !why.empty()) {
                    spec->enabled = false;
                    if (spec->detail.empty()) {
                        spec->detail = std::move(why);
                    }
                }
                return spec;
            };
        }
        return action;
    }
}

#pragma once

#include <functional>
#include <optional>
#include <string>

#include "Action.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actions
{
    /**
     * The least and the most a value action takes.
     */
    struct ValueRange
    {
        float least = 0.0f;
        float most = 0.0f;
    };

    /**
     * What a value action brings of its own, one that reads a value of the game's and sets it; the rest of its action is the
     * same for every value. `set` sets a value and tells the result, and `read` is the value now with how its row offers it,
     * empty while there is none to show. `whyNotSet` is why it can't be set now, empty where it can: it refuses the run and
     * disables the row, which says it where `read` gave no detail of its own. `range`, asked at each run, is what a run may
     * set, wider than the row's where that is a slider's; `outOfRange` refuses the others, both left out where every value
     * goes, as for a toggle.
     */
    struct ValueParts
    {
        std::string id;
        ParamType type = ParamType::Int;
        std::function<ActionResult(float value)> set;
        std::function<std::optional<ValueSpec>()> read;
        std::function<std::string()> whyNotSet;
        std::function<ValueRange()> range;
        std::function<ActionResult(const ValueRange& range)> outOfRange;
    };

    Action valueAction(ValueParts made);
}

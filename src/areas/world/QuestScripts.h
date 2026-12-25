#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "core/game/ConditionLines.h"
#include "core/game/ScriptValues.h"
#include "core/game/StoryManager.h"

namespace cheats_tools::areas::world
{
    // the elements of an array a script's line shows
    inline constexpr std::size_t SHOWN_ELEMENTS = 3;

    /**
     * A read-only line of a quest's page: its key, its value, a note after it, and what the help line has of it.
     */
    struct QuestLine
    {
        std::string key;
        std::string value;
        std::string note;
        std::string help;
    };

    /**
     * What the Story Manager starts a quest by: the event of its record, empty for none, the quest's own conditions on
     * it, and the nodes that hold the quest.
     */
    struct QuestOrigin
    {
        std::string event;
        std::vector<f4cf::game::ConditionLine> conditions;
        std::vector<f4cf::game::StoryStart> starts;
    };

    std::vector<QuestLine> scriptLines(const f4cf::game::AttachedScript& script);
    std::vector<QuestLine> originLines(const QuestOrigin& origin);
}

#pragma once

#include <string>
#include <vector>

#include "core/game/ConditionLines.h"
#include "core/game/StoryManager.h"
#include "ui/ActionRows.h"

namespace cheats_tools::areas::world
{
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

    std::vector<ui::PropLine> originLines(const QuestOrigin& origin);
}

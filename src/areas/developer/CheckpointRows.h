#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "actions/Action.h"
#include "session/Checkpoints.h"
#include "ui/ActionRows.h"
#include "ui/HelpLine.h"
#include "ui/NameRow.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::developer
{
    /**
     * What a page that lists checkpoints asks of the game and the panel, which a test gives without them.
     */
    struct CheckpointsHost
    {
        // the checkpoints of the file, read again at each call
        std::function<session::CheckpointsRead()> read;
        // the loaded character's player ID as checkpoints keep it, empty for none
        std::function<std::string()> playerId;
        // the names of the saves folder's saves
        std::function<std::vector<std::string>()> saves;
        // runs an action with its params as a press on its row does, and gives the row each of its results
        std::function<void(const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult)> run;
    };

    /**
     * Save here, as Developer » Checkpoints and the front page's Saves have it: a Name field, which never takes a '-' or
     * '_', and Save, which makes a named save of now. It keeps the name typed and its last result.
     */
    class SaveHereRow
    {
    public:
        std::optional<ui::PointedRow> draw(const CheckpointsHost& host, const std::function<void()>& onSaved);

    private:
        ui::NameRow _row;
        ui::RowResult _result;
    };

    std::string checkpointKey(const session::Checkpoint& checkpoint);
    std::string checkpointSavedShort(const session::Checkpoint& checkpoint);
    std::string checkpointHelp(const session::Checkpoint& checkpoint);
}

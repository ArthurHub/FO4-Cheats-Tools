#pragma once

#include <functional>
#include <optional>
#include <string>

#include "CheckpointRows.h"
#include "session/Checkpoints.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::developer
{
    /**
     * The front page's Saves, as the design system's FrontPage has it: under its heading Save here, then the loaded
     * character's newest checkpoint with when it was saved and Load, run at once, and Every checkpoint with Open, which
     * shows Developer » Checkpoints. With no checkpoint yet, Save here and a line saying where the saves are listed.
     */
    class SavesView : public ui::PageView
    {
    public:
        SavesView(CheckpointsHost host, std::function<void()> openCheckpoints);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        void shown(bool searching) override;

        // the newest checkpoint the section shows, as it last read the file
        [[nodiscard]] const std::optional<session::Checkpoint>& newest() const
        {
            return _newest;
        }

    private:
        void refresh();
        std::optional<ui::PointedRow> drawNewest();
        std::optional<ui::PointedRow> drawEvery();

        CheckpointsHost _host;
        std::function<void()> _openCheckpoints;

        // the character's newest checkpoint with a save on disk, read again as the front page is shown and after a save
        std::optional<session::Checkpoint> _newest;
        bool _stale = true;

        // Save here, with its name and last result, and the last Load's result
        SaveHereRow _here;
        ui::RowResult _loadResult;
    };
}

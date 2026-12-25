#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "CheckpointRows.h"
#include "search/Search.h"
#include "session/Checkpoints.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::developer
{
    /**
     * Developer » Checkpoints, as the design system's CheckpointsPage: Save here, a Name field and Save, and Snapshot,
     * whose button writes the state for a bug report; then under a plain Saves heading the loaded character's checkpoints newest first, which the panel's search narrows by name.
     * Each is a row with its name, when it was saved, short and muted, Delete, which asks first, and Load in the error
     * tone, run at once, its slot empty. The help line says where it was made, the game's time and when it was saved.
     */
    class CheckpointsView : public ui::PageView
    {
    public:
        explicit CheckpointsView(CheckpointsHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        // the places in the file's checkpoints of those the list shows, in its order, as it last took them
        [[nodiscard]] const std::vector<std::size_t>& shownCheckpoints() const
        {
            return _shown;
        }

    private:
        void refresh();
        std::vector<std::size_t> find(const search::SearchQuery& query) const;
        std::optional<ui::PointedRow> drawHere();
        std::optional<ui::PointedRow> drawSnapshot();
        std::optional<ui::PointedRow> drawCheckpoint(std::size_t place);

        CheckpointsHost _host;
        search::SearchQuery _query;

        // the file as last read, the character's checkpoints with a save on disk, newest first, and those the query
        // finds, taken again as the query changes, the page is shown or a save is done
        session::CheckpointsRead _read;
        std::vector<std::size_t> _listed;
        std::vector<std::size_t> _shown;
        bool _stale = true;

        // Save here, with its name and last result
        SaveHereRow _here;

        // the last Snapshot's, Load's or Delete's key and result, its mark on the row until it is read
        ui::RowResults _results;
    };
}

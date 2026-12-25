#include "CheckpointsView.h"

#include <utility>

#include "SessionActions.h"
#include "SnapshotActions.h"
#include "core/common/Texts.h"
#include "core/game/SaveNames.h"
#include "core/imgui/controls/Rows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

namespace cheats_tools::areas::developer
{
    namespace controls = f4cf::imgui::controls;

    CheckpointsView::CheckpointsView(CheckpointsHost host)
        : _host(std::move(host))
    {}

    /**
     * Save here and Snapshot at the top, then under the Saves heading the list, newest first, each a row. Where the file is not TOML
     * it says what is wrong in place of the list; with no checkpoint, that there is none yet or that the search found
     * none.
     */
    std::optional<ui::PointedRow> CheckpointsView::draw([[maybe_unused]] const float width, [[maybe_unused]] const float height)
    {
        if (_stale) {
            refresh();
        }
        auto pointed = drawHere();
        if (auto snapshot = drawSnapshot()) {
            pointed = std::move(snapshot);
        }
        controls::sectionHeading(common::text("checkpoints.section"), ImGui::GetCursorScreenPos().x + controls::rowWidth());
        if (!_read.error.empty()) {
            ui::drawMutedText(common::formatText("checkpoints.fileError", _read.error), controls::rowWidth());
        } else if (_shown.empty()) {
            ui::drawMutedText(common::text(_query.empty() || _listed.empty() ? "checkpoints.none" : "checkpoints.nothingMatches"), controls::rowWidth());
        }
        for (const auto place : _shown) {
            if (auto rowPointed = drawCheckpoint(place)) {
                pointed = std::move(rowPointed);
            }
        }
        // a save's result can change the file as the rows are drawn
        if (_stale) {
            refresh();
        }
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the checkpoints it finds by name, and answers how many of them
     * match it, and Snapshot where its name does, which the area list counts. Asking reads the file the first time.
     */
    std::size_t CheckpointsView::search(const search::SearchQuery& query)
    {
        _query = query;
        if (_stale) {
            refresh();
        } else {
            _shown = find(_query);
        }
        if (query.empty()) {
            return 0;
        }
        return _shown.size() + (search::matches(query, search::FoldedName(common::text(std::string("action.") + SNAPSHOT))) ? 1 : 0);
    }

    /**
     * The page is shown: the file and the saves folder are read again, as a save may have been deleted in the game's
     * Load menu or the file edited by hand.
     */
    void CheckpointsView::shown([[maybe_unused]] const bool searching)
    {
        _stale = true;
    }

    /**
     * Reads the file and the saves folder again and takes the character's list (session::listedCheckpoints).
     */
    void CheckpointsView::refresh()
    {
        _read = _host.read ? _host.read() : session::CheckpointsRead{};
        _listed = session::listedCheckpoints(_read.checkpoints, _host.playerId ? _host.playerId() : std::string(), _host.saves ? _host.saves() : std::vector<std::string>{});
        _shown = find(_query);
        _stale = false;
    }

    /**
     * The places of the listed checkpoints whose names the query finds, newest first; every one for an empty query.
     */
    std::vector<std::size_t> CheckpointsView::find(const search::SearchQuery& query) const
    {
        std::vector<std::size_t> places;
        for (const auto place : _listed) {
            if (query.empty() || search::matches(query, search::FoldedName(_read.checkpoints[place].name))) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * Save here at the cursor (SaveHereRow), a save done reading the list again.
     */
    std::optional<ui::PointedRow> CheckpointsView::drawHere()
    {
        return _here.draw(_host, [this] {
            _stale = true;
        });
    }

    /**
     * Snapshot at the cursor, an action row: Write, which writes the file, whose name the help line tells.
     */
    std::optional<ui::PointedRow> CheckpointsView::drawSnapshot()
    {
        const auto label = common::text(std::string("action.") + SNAPSHOT);
        const auto found = ui::foundIn(_query, label);
        const ui::RowFavorite favorite{ .action = SNAPSHOT };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = SNAPSHOT,
                .label = label,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + SNAPSHOT + ".button");
                    },
                .found = found,
                .favorite = &favorite },
            stop,
            _results,
            [](const ui::ActionRowDrawn&) {
                return common::text(std::string("action.") + SNAPSHOT + ".help");
            });
        if (drawn.pressed && _host.run) {
            _host.run(SNAPSHOT, {}, _results.keeper(SNAPSHOT));
        }
        return drawn.pointed;
    }

    /**
     * A checkpoint's row at the cursor, an action row (ui::drawActionRow): its name, when it was saved as its muted
     * detail, Delete, which asks first, then Load in the error tone, run at once, as a destructive row that does not
     * ask; pressed on its buttons only, its slot empty, as neither is a favorite. A Delete done reads the list again. The
     * help line says where and when it was made and what Load does, or what Delete does.
     */
    std::optional<ui::PointedRow> CheckpointsView::drawCheckpoint(const std::size_t place)
    {
        const auto checkpoint = _read.checkpoints[place];
        const auto key = checkpointKey(checkpoint);
        const auto save = f4cf::game::saveFileName(checkpoint.name, checkpoint.playerId);
        const auto found = ui::foundIn(_query, checkpoint.name);
        const auto detail = checkpointSavedShort(checkpoint);
        const auto deleteText = common::text(std::string("action.") + DELETE_CHECKPOINT + ".button");
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = checkpoint.name,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + LOAD + ".button");
                    },
                .tone = controls::Tone::Error,
                .found = found,
                .secondText = deleteText,
                .wholeRow = false,
                .detail = detail },
            stop,
            _results,
            [&](const ui::ActionRowDrawn& row) {
                return row.onSecond ? common::text(std::string("action.") + DELETE_CHECKPOINT + ".help") : checkpointHelp(checkpoint);
            });
        if (drawn.pressed && _host.run) {
            _host.run(LOAD, { { "save", save } }, _results.keeper(key));
        } else if (drawn.second && _host.run) {
            // a checkpoint deleted changes the list, which is read again
            _host.run(DELETE_CHECKPOINT, { { "save", save } }, [this, key](const actions::ActionResult& result) {
                _results.set(key, result);
                if (result.isDone()) {
                    _stale = true;
                }
            });
        }
        return drawn.pointed;
    }
}

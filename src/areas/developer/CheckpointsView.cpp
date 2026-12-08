#include "CheckpointsView.h"

#include <ctime>
#include <format>
#include <utility>

#include "SaveNames.h"
#include "SessionActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "navigation/Bookmarks.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

using cheats_tools::session::Checkpoint;

namespace
{
    namespace controls = f4cf::imgui::controls;

    // the key of Save here's row: its text, and its targets
    constexpr auto HERE_KEY = "checkpoints.here";

    // the characters a save's name never has, as the game reads the player ID after the first of them
    constexpr auto EXCLUDED = "-_";

    /**
     * A checkpoint's row key: its save file's name, as Load takes it.
     */
    std::string checkpointKey(const Checkpoint& checkpoint)
    {
        return "checkpoint:" + cheats_tools::session::saveFileName(checkpoint.name, checkpoint.playerId);
    }

    /**
     * The computer's year now, which a date of this year is told without.
     */
    int currentYear()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return local.tm_year + 1900;
    }

    /**
     * When a checkpoint was saved, short, beside its Load: "6 Dec 09:41"; empty where its time does not read.
     */
    std::string savedShort(const Checkpoint& checkpoint)
    {
        const auto saved = cheats_tools::navigation::parseSaved(checkpoint.saved);
        if (!saved) {
            return {};
        }
        const auto date = common::formatText("bookmarks.dateShort", saved->day, common::text(std::format("bookmarks.monthShort.{}", saved->month)));
        return std::format("{} {:02}:{:02}", date, saved->hour, saved->minute);
    }

    /**
     * Where a checkpoint was made, the game's time then and when it was saved, and what Load does, after the name the
     * help line puts first: "Corvega Assembly Plant, 21:14 in game; saved 6 December, 09:41. Load loses ...", the year
     * told where it is not this one, and each part left out where the file has none that reads.
     */
    std::string checkpointHelp(const Checkpoint& checkpoint)
    {
        std::string where = checkpoint.place;
        // the game's time as `YYYY-MM-DDTHH:MM`, its clock after the T
        if (checkpoint.gameTime.size() >= 16 && checkpoint.gameTime[10] == 'T') {
            const auto clock = checkpoint.gameTime.substr(11, 5);
            where = where.empty() ? common::formatText("checkpoints.row.gameTime", clock) : common::formatText("checkpoints.row.placeTime", where, clock);
        }
        std::string text;
        if (const auto saved = cheats_tools::navigation::parseSaved(checkpoint.saved)) {
            const auto month = common::text(std::format("bookmarks.month.{}", saved->month));
            const auto date =
                saved->year == currentYear() ? common::formatText("bookmarks.date", saved->day, month) : common::formatText("bookmarks.dateYear", saved->day, month, saved->year);
            const auto time = std::format("{:02}:{:02}", saved->hour, saved->minute);
            text = where.empty() ? common::formatText("checkpoints.row.savedOnly", date, time) : common::formatText("checkpoints.row.saved", where, date, time);
        } else if (!where.empty()) {
            text = where + ".";
        }
        return text.empty() ? common::text("checkpoints.row.load") : text + " " + common::text("checkpoints.row.load");
    }
}

namespace cheats_tools::areas::developer
{
    CheckpointsView::CheckpointsView(CheckpointsHost host)
        : _host(std::move(host))
    {}

    /**
     * Save here at the top, then under the Saves heading the list, newest first, each a row. Where the file is not TOML
     * it says what is wrong in place of the list; with no checkpoint, that there is none yet or that the search found
     * none.
     */
    std::optional<ui::PointedRow> CheckpointsView::draw([[maybe_unused]] const float width, [[maybe_unused]] const float height)
    {
        if (_stale) {
            refresh();
        }
        auto pointed = drawHere();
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
     * match it, which the area list counts. Asking reads the file the first time.
     */
    std::size_t CheckpointsView::search(const search::SearchQuery& query)
    {
        _query = query;
        if (_stale) {
            refresh();
        } else {
            _shown = find(_query);
        }
        return query.empty() ? 0 : _shown.size();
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
     * Save here at the cursor: the Name field, which never takes a '-' or '_', and Save, which makes a named save of
     * now with the name typed, or the place with none. A save done clears the field and reads the list again. Disabled
     * where the game does not save now, the help line saying why.
     */
    std::optional<ui::PointedRow> CheckpointsView::drawHere()
    {
        const bool blocked = _host.saveBlocked && _host.saveBlocked();
        const auto label = common::text(HERE_KEY);
        const auto placeholder = common::text("checkpoints.here.placeholder");
        const auto button = common::text("checkpoints.here.save");
        const auto drawn = _here.draw(ImGui::GetCursorScreenPos(),
            { .key = HERE_KEY,
                .label = label,
                .placeholder = placeholder,
                .buttonText = button,
                .maxLength = static_cast<int>(SAVE_NAME_MAX_LENGTH),
                .mark = _hereResult.mark(),
                .disabled = blocked,
                .excluded = EXCLUDED });
        if (drawn.given && _host.run) {
            _host.run(SAVE, { { "name", _here.name() } }, [this](const actions::ActionResult& result) {
                _hereResult.set(result);
                if (result.isDone()) {
                    _here.clear();
                    _stale = true;
                }
            });
        }
        _hereResult.follow(drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        std::string help;
        if (blocked) {
            help = common::text("checkpoints.here.survival");
        } else {
            help = common::text(drawn.onField ? "checkpoints.here.field.help" : std::string("action.") + SAVE + ".help");
        }
        ui::PointedRow pointed{ .text = label, .help = std::move(help) };
        _hereResult.tell(pointed);
        return pointed;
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
        const auto save = session::saveFileName(checkpoint.name, checkpoint.playerId);
        const auto found = ui::foundIn(_query, checkpoint.name);
        const auto detail = savedShort(checkpoint);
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
                .mark = _resultSave == save ? _result.mark() : controls::Mark::None,
                .found = found,
                .secondText = deleteText,
                .wholeRow = false,
                .detail = detail },
            stop);
        if (drawn.pressed && _host.run) {
            _host.run(LOAD, { { "save", save } }, [this, save](const actions::ActionResult& result) {
                _result.set(result);
                _resultSave = save;
            });
        } else if (drawn.second && _host.run) {
            _host.run(DELETE_CHECKPOINT, { { "save", save } }, [this, save](const actions::ActionResult& result) {
                _result.set(result);
                _resultSave = save;
                if (result.isDone()) {
                    _stale = true;
                }
            });
        }
        if (_resultSave == save) {
            _result.follow(drawn.hovered);
        }
        if (!drawn.hovered) {
            return std::nullopt;
        }
        ui::PointedRow pointed{ .text = checkpoint.name, .help = drawn.onSecond ? common::text(std::string("action.") + DELETE_CHECKPOINT + ".help") : checkpointHelp(checkpoint) };
        if (_resultSave == save) {
            _result.tell(pointed);
        }
        return pointed;
    }
}

#include "CheckpointRows.h"

#include <ctime>
#include <format>

#include "SessionActions.h"
#include "core/common/Texts.h"
#include "core/game/SaveNames.h"
#include "navigation/Bookmarks.h"

using cheats_tools::session::Checkpoint;

namespace
{
    // the key of Save here's row: its text, and its targets
    constexpr auto HERE_KEY = "checkpoints.here";

    // the characters a save's name never has, as the game reads the player ID after the first of them
    constexpr auto EXCLUDED = "-_";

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
}

namespace cheats_tools::areas::developer
{
    /**
     * Save here at the cursor: the Name field and Save, which makes a named save of now with the name typed, or the
     * place with none. A save done clears the field and calls onSaved, so the list is read again. A Survival save saves
     * here too.
     */
    std::optional<ui::PointedRow> SaveHereRow::draw(const CheckpointsHost& host, const std::function<void()>& onSaved)
    {
        const auto label = common::text(HERE_KEY);
        const auto placeholder = common::text("checkpoints.here.placeholder");
        const auto button = common::text("checkpoints.here.save");
        const auto drawn = _row.draw(ImGui::GetCursorScreenPos(),
            { .key = HERE_KEY,
                .label = label,
                .placeholder = placeholder,
                .buttonText = button,
                .maxLength = static_cast<int>(session::SAVE_NAME_MAX_LENGTH),
                .mark = _result.mark(),
                .excluded = EXCLUDED });
        if (drawn.given && host.run) {
            host.run(SAVE, { { "name", _row.name() } }, [this, onSaved](const actions::ActionResult& result) {
                _result.set(result);
                if (result.isDone()) {
                    _row.clear();
                    if (onSaved) {
                        onSaved();
                    }
                }
            });
        }
        _result.follow(drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        ui::PointedRow pointed{ .text = label, .help = common::text(drawn.onField ? "checkpoints.here.field.help" : std::string("action.") + SAVE + ".help") };
        _result.tell(pointed);
        return pointed;
    }

    /**
     * A checkpoint's row key: its save file's name, as Load takes it.
     */
    std::string checkpointKey(const Checkpoint& checkpoint)
    {
        return "checkpoint:" + f4cf::game::saveFileName(checkpoint.name, checkpoint.playerId);
    }

    /**
     * When a checkpoint was saved, short, beside its Load: "6 Dec 09:41"; empty where its time does not read.
     */
    std::string checkpointSavedShort(const Checkpoint& checkpoint)
    {
        const auto saved = navigation::parseSaved(checkpoint.saved);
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
        if (const auto saved = navigation::parseSaved(checkpoint.saved)) {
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

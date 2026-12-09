#include "SavesView.h"

#include <utility>

#include "SessionActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "ui/Drawing.h"

namespace cheats_tools::areas::developer
{
    namespace controls = f4cf::imgui::controls;

    namespace
    {
        // the key of Every checkpoint's row: its text, and its target
        constexpr auto EVERY_KEY = "frontPage.everyCheckpoint";
    }

    SavesView::SavesView(CheckpointsHost host, std::function<void()> openCheckpoints)
        : _host(std::move(host)),
          _openCheckpoints(std::move(openCheckpoints))
    {}

    /**
     * The Saves heading, Save here, then the newest checkpoint and Every checkpoint, or with none a line saying the saves
     * made here are listed on Developer » Checkpoints.
     */
    std::optional<ui::PointedRow> SavesView::draw([[maybe_unused]] const float width, [[maybe_unused]] const float height)
    {
        if (_stale) {
            refresh();
        }
        controls::sectionHeading(common::text("frontPage.saves"), ImGui::GetCursorScreenPos().x + controls::rowWidth());
        auto pointed = _here.draw(_host, [this] {
            _stale = true;
        });
        if (!_newest) {
            ui::drawText(common::text("frontPage.savesNone"), controls::rowWidth());
            return pointed;
        }
        if (auto rowPointed = drawNewest()) {
            pointed = std::move(rowPointed);
        }
        if (auto rowPointed = drawEvery()) {
            pointed = std::move(rowPointed);
        }
        return pointed;
    }

    /**
     * The front page is shown: the file and the saves folder are read again, as a save may have been made or deleted on
     * Developer » Checkpoints, in the game's Load menu or by hand.
     */
    void SavesView::shown([[maybe_unused]] const bool searching)
    {
        _stale = true;
    }

    /**
     * Reads the file and the saves folder again and takes the character's newest checkpoint (session::listedCheckpoints'
     * first), none where it has none or the file is not TOML.
     */
    void SavesView::refresh()
    {
        const auto read = _host.read ? _host.read() : session::CheckpointsRead{};
        const auto listed =
            session::listedCheckpoints(read.checkpoints, _host.playerId ? _host.playerId() : std::string(), _host.saves ? _host.saves() : std::vector<std::string>{});
        _newest = listed.empty() ? std::nullopt : std::optional(read.checkpoints[listed.front()]);
        _stale = false;
    }

    /**
     * The newest checkpoint's row, as on Developer » Checkpoints but with no Delete: its name, when it was saved, muted,
     * and Load in the error tone, pressed on its button only and run at once. The help line says where and when it was
     * made and what Load does.
     */
    std::optional<ui::PointedRow> SavesView::drawNewest()
    {
        const auto checkpoint = *_newest;
        const auto key = checkpointKey(checkpoint);
        const auto save = session::saveFileName(checkpoint.name, checkpoint.playerId);
        const auto detail = checkpointSavedShort(checkpoint);
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = checkpoint.name,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + LOAD + ".button");
                    },
                .tone = controls::Tone::Error,
                .mark = _loadResult.mark(),
                .wholeRow = false,
                .detail = detail },
            stop);
        if (drawn.pressed && _host.run) {
            _host.run(LOAD, { { "save", save } }, [this](const actions::ActionResult& result) {
                _loadResult.set(result);
            });
        }
        _loadResult.follow(drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        ui::PointedRow pointed{ .text = checkpoint.name, .help = checkpointHelp(checkpoint) };
        _loadResult.tell(pointed);
        return pointed;
    }

    /**
     * Every checkpoint, with Open, which shows Developer » Checkpoints.
     */
    std::optional<ui::PointedRow> SavesView::drawEvery()
    {
        const auto label = common::text(EVERY_KEY);
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = EVERY_KEY,
                .label = label,
                .buttonText =
                    [](int) {
                        return common::text("frontPage.open");
                    } },
            stop);
        if (drawn.pressed && _openCheckpoints) {
            _openCheckpoints();
        }
        if (!drawn.hovered) {
            return std::nullopt;
        }
        return ui::PointedRow{ .text = label, .help = common::text("frontPage.everyCheckpoint.help") };
    }
}

#include "PlaybackView.h"

#include <algorithm>
#include <format>

#include <imgui.h>

#include "core/common/Texts.h"
#include "core/perf/Perf.h"

using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;

namespace cheats_tools::areas::playback
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the choices and Stop at the top as the list's lead, then the
     * rows.
     */
    std::optional<ui::PointedRow> PlaybackView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = _page.listId,
                .index = index,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(std::nullopt, _browser.query()).size();
                    },
                .lead =
                    [&] {
                        return lead(*index);
                    },
                .drawRow =
                    [&](std::size_t, const std::size_t row, float) {
                        return drawRow(*index, _listed[row]);
                    } });
    }

    /**
     * Keeps the panel's query, so the page shows only what it finds, and answers how many of the load order match it, which
     * the area list counts.
     */
    std::size_t PlaybackView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("PlaybackView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every plugin, as the area list counted it.
     */
    void PlaybackView::shown(const bool searching)
    {
        if (searching && _plugin) {
            setSource(std::nullopt);
        }
    }

    void PlaybackView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void PlaybackView::refresh(const RecordIndex& index)
    {
        _listed = index.find(_plugin, _browser.query());
        _browser.list().setSections({ { .id = "all", .name = {}, .count = _listed.size(), .rows = _listed.size() } }, ui::Headings::None);
        const auto everywhere = index.find(std::nullopt, _browser.query());
        std::vector<std::size_t> ofPlugin(index.plugins().size());
        for (const auto place : everywhere) {
            ++ofPlugin[index.records()[place].plugin];
        }
        _sources = ui::pluginOptions(common::text(_page.allPlugins), index, _plugin, [&](const std::optional<std::size_t> plugin) {
            return plugin ? ofPlugin[*plugin] : everywhere.size();
        });
        if (*_page.whereKey) {
            const std::string where(_page.whereKey);
            _places.clear();
            _places.add(false, common::text(where + ".you"));
            _places.add(true, common::text(where + ".target"));
        }
    }

    ui::FilterLead PlaybackView::lead(const RecordIndex& index)
    {
        ui::FilterLead lead{ .heading = _sources.nameOf(_plugin), .listed = _listed.size() };
        lead.choices.push_back(_sources.choice(_page.fromKey, _plugin, common::text(std::string(_page.fromKey) + ".help"), [this](const auto chosen) {
            setSource(chosen);
        }));
        if (*_page.whereKey) {
            lead.choices.push_back(_places.choice(_page.whereKey, _atTarget, common::text(std::string(_page.whereKey) + ".help"), [this](const bool atTarget) {
                _atTarget = atTarget;
            }));
        }
        lead.ownRows.push_back([this, &index](const ImVec2& pos) {
            return drawStop(index, pos);
        });
        return lead;
    }

    /**
     * Stop, with what plays, so it is at hand whichever row played it.
     */
    std::optional<ui::PointedRow> PlaybackView::drawStop(const RecordIndex& index, const ImVec2& pos)
    {
        const auto playing = _host.playing();
        const auto listed = std::ranges::find(index.records(), playing, &ListedRecord::formId);
        const auto name = playing == 0 ? std::string() : listed == index.records().end() ? std::format("{:08X}", playing) : listed->editorId;
        const auto whyNot = _host.whyNotStop();
        const auto key = std::string("action.") + _page.stopAction;
        const auto label = common::text(key);
        const auto drawn = drawActionRow(pos,
            { .key = _page.stopAction,
                .label = label,
                .buttonText =
                    [&key](int) {
                        return common::text(key + ".button");
                    },
                .enabled = whyNot.empty(),
                .detail = name },
            _noStop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return whyNot.empty() ? common::text(key + ".help") : whyNot;
            });
        if (drawn.pressed) {
            _host.run(_page.stopAction, {}, _results.keeper(_page.stopAction));
        }
        return drawn.pointed;
    }

    /**
     * A row: its editor ID, Conditions where it has any, and Play; the one that plays, or played last, says so. The help line has its form ID
     * and plugin and what it plays, or why none can be played.
     */
    std::optional<ui::PointedRow> PlaybackView::drawRow(const RecordIndex& index, const std::size_t place)
    {
        const auto& listed = index.records()[place];
        const auto& plugin = index.plugins()[listed.plugin];
        const auto key = std::format("{}:0x{:X}", plugin, listed.localId);
        const auto whyNot = _host.whyNot(_atTarget);
        const auto conditions = _host.hasConditions && _host.hasConditions(listed) ? common::text("effects.conditions") : std::string();
        const auto detail = _host.playing() == listed.formId ? common::text(_page.playingText) : std::string();
        const auto found = ui::foundInIdentifier(_browser.query(), listed.editorId);
        const auto drawn = drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = listed.editorId,
                .buttonText =
                    [this](int) {
                        return common::text(_page.playText);
                    },
                .enabled = whyNot.empty(),
                .found = found,
                .secondText = conditions,
                .secondWhileDisabled = true,
                .wholeRow = false,
                .detail = detail },
            _noStop,
            _results,
            [&](const ui::ActionRowDrawn& on) {
                if (on.onSecond) {
                    return common::text(std::string(_page.playText) + ".conditions.help");
                }
                const auto help = _host.help(listed, plugin);
                return whyNot.empty() ? help : help + " " + whyNot;
            });
        if (drawn.second) {
            _host.openConditions(listed);
        } else if (drawn.pressed) {
            actions::ParamValues params{ { _page.formParam, actions::FormRef{ .plugin = plugin, .localId = listed.localId } } };
            if (*_page.whereKey) {
                params.insert_or_assign(_page.atTargetParam, _atTarget);
            }
            _host.run(_page.playAction, params, _results.keeper(key));
        }
        return drawn.pointed;
    }
}

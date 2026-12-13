#include "QuestsView.h"

#include <algorithm>
#include <format>
#include <utility>

#include <imgui_internal.h>

#include "core/common/Texts.h"
#include "core/imgui/controls/Choices.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/perf/Perf.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

using cheats_tools::world::QUEST_STATUS_IDS;
using cheats_tools::world::QuestIndex;
using cheats_tools::world::QuestStatus;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the keys of the filters' rows: their texts, and their targets
    constexpr auto FROM_KEY = "quests.from";
    constexpr auto TYPE_KEY = "quests.type";
    constexpr auto PIP_BOY_ONLY_KEY = "quests.option.pipBoyOnly";
    constexpr auto HIDE_CONTROL_KEY = "quests.option.hideControl";

    // the source the search shows its quests from, as the area list counts them
    constexpr std::size_t ALL_PLUGINS = 0;

    /**
     * A quest's target key: its plugin and its form ID within it.
     */
    std::string questKey(const QuestIndex& index, const cheats_tools::world::QuestEntry& entry)
    {
        return std::format("{}:0x{:X}", index.plugins()[entry.plugin], entry.localId);
    }

    /**
     * The time ImGui keeps, for the states' reads; 0 outside a frame.
     */
    double now()
    {
        return ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0;
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Running, not shown, Completed and Not running start folded: Running, as the Pip-Boy lists it, is what a test
     * looks at first.
     */
    QuestsView::QuestsView(QuestsHost host)
        : _host(std::move(host))
    {
        _browser.list().toggle(std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(QuestStatus::RunningNotShown)]));
        _browser.list().toggle(std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(QuestStatus::Completed)]));
        _browser.list().toggle(std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(QuestStatus::NotRunning)]));
    }

    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * quests in their sections. The states are read again every QUEST_STATES_SECONDS, the list keeping its place.
     */
    std::optional<ui::PointedRow> QuestsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        const ui::FilteredFrame frame{ .id = "QuestRows",
            .index = index,
            .revision = index ? index->revision() : 0,
            .refresh =
                [&] {
                    refresh(*index);
                },
            .countEverywhere =
                [&] {
                    return index->find(ALL_PLUGINS, std::nullopt, _browser.query()).size();
                },
            .lead =
                [&] {
                    return lead(*index);
                },
            .drawRow =
                [&](const std::size_t section, const std::size_t row, float) {
                    return drawQuest(*index, _sections[section].quests[row]);
                } };
        // taking the rows again reads the states too
        if (index && !_browser.takesRowsAgain(frame) && (_readAt < 0.0 || now() - _readAt >= QUEST_STATES_SECONDS)) {
            readStates(*index, false);
        }
        return _browser.draw(width, height, frame);
    }

    /**
     * Keeps the panel's query, so the list shows only the quests it finds, and answers how many quests of every plugin
     * and type match it, which the area list counts. Asking reads the quests the first time.
     */
    std::size_t QuestsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("QuestsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(ALL_PLUGINS, std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every plugin and type, as the area list
     * counted it.
     */
    void QuestsView::shown(const bool searching)
    {
        if (searching) {
            _source = ALL_PLUGINS;
            _type.reset();
        }
        _browser.markStale();
    }

    /**
     * A quest's action ran: the states are read again on the next frame, the list keeping its place.
     */
    void QuestsView::questsChanged()
    {
        _readAt = -1.0;
    }

    void QuestsView::setSource(const std::size_t source)
    {
        _source = source;
        _browser.markStale();
    }

    void QuestsView::setType(const std::optional<int> type)
    {
        _type = type;
        _browser.markStale();
    }

    /**
     * The name a quest's row shows: the game's, its tokens filled in, for a running quest whose name has them, as the
     * states were last read; else the index's.
     */
    const std::string& QuestsView::rowName(const QuestIndex& index, const std::size_t place) const
    {
        const auto filled = _filledNames.find(place);
        return filled == _filledNames.end() ? index.shownName(place) : filled->second;
    }

    std::vector<std::pair<std::string, std::vector<std::size_t>>> QuestsView::sections() const
    {
        std::vector<std::pair<std::string, std::vector<std::size_t>>> sections;
        for (const auto& section : _sections) {
            sections.emplace_back(std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(section.status)]), section.quests);
        }
        return sections;
    }

    /**
     * A type's name in the Type list: All for none, the game's name for a value it names, else "Type 11".
     */
    std::string QuestsView::typeName(const std::optional<int> type) const
    {
        if (!type) {
            return common::text("quests.type.all");
        }
        const auto id = cheats_tools::world::questTypeId(*type);
        return id.empty() ? common::formatText("quest.type.number", *type) : common::text("quest.type." + std::string(id));
    }

    /**
     * Takes the list's quests again, and the From and Type lists' options: All plugins and each plugin with quests of
     * the type, each with its count; All and each type value the plugin has quests of, each with its count. The option
     * chosen stays listed. A source the index does not have is All plugins. Then the states, the list to its top.
     */
    void QuestsView::refresh(const QuestIndex& index)
    {
        if (_source >= index.sources().size()) {
            _source = ALL_PLUGINS;
        }
        _shown = index.find(_source, _type, _browser.query());

        _sourcePlaces.clear();
        _sourceNames.clear();
        _sourceCounts.clear();
        for (std::size_t place = 0; place < index.sources().size(); ++place) {
            const auto count = index.count(place, _type);
            if (place != ALL_PLUGINS && place != _source && count == 0) {
                continue;
            }
            const auto& source = index.sources()[place];
            _sourcePlaces.push_back(place);
            _sourceNames.push_back(source.allPlugins ? common::text("quests.source.all") : index.plugins()[source.plugin]);
            _sourceCounts.push_back(std::to_string(count));
        }

        _typeOptions.clear();
        _typeNames.clear();
        _typeCounts.clear();
        std::vector<std::optional<int>> types{ std::nullopt };
        types.insert(types.end(), index.types().begin(), index.types().end());
        for (const auto& type : types) {
            const auto count = index.count(_source, type);
            if (type && type != _type && count == 0) {
                continue;
            }
            _typeOptions.push_back(type);
            _typeNames.push_back(typeName(type));
            _typeCounts.push_back(std::to_string(count));
        }
        readStates(index, true);
    }

    /**
     * Reads the game's state of each quest the list shows and puts it in its status's section, the sections in the
     * design's order, one with no quests left out; a quest the game no longer has is Not running. Folding headings, or
     * a lone section's name. `toTop` scrolls the list to its top, as a new list does; a read of the states keeps its place.
     */
    void QuestsView::readStates(const QuestIndex& index, const bool toTop)
    {
        F4CF_PERF_SCOPE("QuestsView::readStates");
        _readAt = now();
        std::array<std::vector<std::size_t>, cheats_tools::world::QUEST_STATUS_COUNT> byStatus;
        _filledNames.clear();
        for (const auto place : _shown) {
            const auto state = _host.state ? _host.state(index.entries()[place].formId) : std::nullopt;
            if (state && !state->name.empty()) {
                _filledNames.emplace(place, state->name);
            }
            byStatus[static_cast<std::size_t>(state ? state->status() : QuestStatus::NotRunning)].push_back(place);
        }
        _sections.clear();
        for (std::size_t status = 0; status < byStatus.size(); ++status) {
            if (!byStatus[status].empty()) {
                _sections.push_back({ .status = static_cast<QuestStatus>(status), .quests = std::move(byStatus[status]) });
            }
        }
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            const auto id = std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(section.status)]);
            sections.push_back({ .id = id, .name = common::text("quest.status." + id), .count = section.quests.size(), .rows = section.quests.size() });
        }
        _browser.list().setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain, toTop);
    }

    /**
     * What stands above the quests: the heading, what the filters choose, "Fallout4.esm · All types"; From and Type,
     * each its options with their counts, a rule after All plugins; and the Options' switches, Pip-Boy quests only and
     * Hide control quests, on as the index lists, set for the session through the host, never saved.
     */
    ui::FilterLead QuestsView::lead(const QuestIndex& index)
    {
        const auto source = static_cast<std::size_t>(std::ranges::find(_sourcePlaces, _source) - _sourcePlaces.begin());
        auto heading = source < _sourceNames.size() ? _sourceNames[source] : std::string();
        heading += " \xC2\xB7 " + (_type ? typeName(_type) : common::text("quests.heading.allTypes"));
        ui::FilterLead lead{ .heading = std::move(heading), .listed = _shown.size() };
        const auto fromCount = index.count(_source, std::nullopt);
        lead.choices.push_back({ .key = FROM_KEY,
            .names = { _sourceNames.begin(), _sourceNames.end() },
            .chosen = source,
            .counts = { _sourceCounts.begin(), _sourceCounts.end() },
            .ruleAfter = 0,
            .help = common::pluralText("quests.from.help", fromCount, fromCount),
            .pick = [this](const std::size_t option) {
                setSource(_sourcePlaces[option]);
            } });
        const auto typeCount = index.count(_source, _type);
        lead.choices.push_back({ .key = TYPE_KEY,
            .names = { _typeNames.begin(), _typeNames.end() },
            .chosen = static_cast<std::size_t>(std::ranges::find(_typeOptions, _type) - _typeOptions.begin()),
            .counts = { _typeCounts.begin(), _typeCounts.end() },
            .help = common::pluralText("quests.type.help", typeCount, typeCount),
            .pick = [this](const std::size_t option) {
                setType(_typeOptions[option]);
            } });
        const auto options = index.options();
        ui::FilterSwitch pipBoyOnly{ .key = PIP_BOY_ONLY_KEY, .on = options.pipBoyOnly };
        ui::FilterSwitch hideControl{ .key = HIDE_CONTROL_KEY, .on = options.hideControl };
        if (_host.setOptions) {
            pipBoyOnly.set = [this, options](const bool on) {
                auto changed = options;
                changed.pipBoyOnly = on;
                _host.setOptions(changed);
            };
            hideControl.set = [this, options](const bool on) {
                auto changed = options;
                changed.hideControl = on;
                _host.setOptions(changed);
            };
        }
        lead.options.push_back(std::move(pipBoyOnly));
        lead.options.push_back(std::move(hideControl));
        return lead;
    }

    /**
     * A quest's row: the name it is shown by (the game's, its tokens filled in, for a running quest), what of it the search found, and Open, which opens its page a level down,
     * pressed on the button only; disabled while there is no page to open. No star: opening a page is not an action.
     * The help line has its type and plugin.
     */
    std::optional<ui::PointedRow> QuestsView::drawQuest(const QuestIndex& index, const std::size_t quest)
    {
        const auto& entry = index.entries()[quest];
        const auto key = questKey(index, entry);
        const auto& name = rowName(index, quest);
        const auto found = ui::foundIn(_browser.query(), name);
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = name,
                .buttonText =
                    [](int) {
                        return common::text("quests.open");
                    },
                .enabled = static_cast<bool>(_host.open),
                .found = found,
                .wholeRow = false },
            stop);
        if (drawn.pressed && _host.open) {
            _host.open(entry.formId);
        }
        if (drawn.hovered) {
            return ui::PointedRow{ .text = name, .help = common::formatText("quests.row.help", typeName(entry.type), index.plugins()[entry.plugin]) };
        }
        return std::nullopt;
    }
}

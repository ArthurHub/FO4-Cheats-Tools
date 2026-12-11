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
#include "ui/SectionedListPane.h"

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
    constexpr auto FILTERS_KEY = "quests.filters";
    constexpr auto OPTIONS_KEY = "quests.options";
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
        _list.toggle(std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(QuestStatus::RunningNotShown)]));
        _list.toggle(std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(QuestStatus::Completed)]));
        _list.toggle(std::string(QUEST_STATUS_IDS[static_cast<std::size_t>(QuestStatus::NotRunning)]));
    }

    /**
     * The whole page in one scrolling pane, as Actors » Spawn's: the filters' folding heading and, while it is open,
     * From, Type and Options, at the top as the list's lead, a rule under them; then the quests in their sections. The
     * states are read again every QUEST_STATES_SECONDS, the list keeping its place. Before the game's data is loaded it
     * says the quests are read then.
     */
    std::optional<ui::PointedRow> QuestsView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto index = _host.index();
        if (!index) {
            ui::drawMutedText(common::text("quests.notReadYet"), width);
            return std::nullopt;
        }
        if (_list.stale() || _shownIndex != index || _shownRevision != index->revision()) {
            refresh(*index);
        } else if (_readAt < 0.0 || now() - _readAt >= QUEST_STATES_SECONDS) {
            readStates(*index, false);
        }

        const float rowStep = look().controlHeight + look().space2 * 2.0f;
        const float filtersTop = look().controlHeight + look().space2;
        // From, Type and the Options heading, and its two switches while it is open
        const float filterRows = _optionsFolded ? 3.0f : 5.0f;
        const float ruleTop = _filtersFolded ? rowStep : filtersTop + rowStep * filterRows;
        auto pointed = ui::drawSectionedList(_list,
            { .id = "QuestRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "quests.section",
                .empty = _matchesElsewhere > 0 ? common::pluralText("quests.matchesElsewhere", _matchesElsewhere, _matchesElsewhere)
                                               : common::text(_list.query().empty() ? "quests.nothingHere" : "quests.nothingMatches"),
                .leadHeight = ruleTop + look().frameBorderSize + look().space2,
                .lead =
                    [&](float, float) {
                        const auto top = ImGui::GetCursorScreenPos();
                        const float rowWidth = controls::rowWidth();
                        ImGui::GetWindowDrawList()->AddLine(ImVec2(top.x, top.y + ruleTop), ImVec2(top.x + rowWidth, top.y + ruleTop), colors().rule, look().frameBorderSize);
                        std::optional<ui::PointedRow> leadPointed;
                        if (!_filtersFolded) {
                            const float rowsTop = top.y + filtersTop;
                            if (auto options = drawOptions(*index, ImVec2(top.x, rowsTop + rowStep * 2.0f), rowWidth, rowStep)) {
                                leadPointed = std::move(options);
                            }
                            const auto fromCount = index->count(_source, std::nullopt);
                            const auto fromChosen = static_cast<std::size_t>(std::ranges::find(_sourcePlaces, _source) - _sourcePlaces.begin());
                            if (auto from = drawChoice(FROM_KEY,
                                    ImVec2(top.x, rowsTop),
                                    fromChosen,
                                    _sourceNames,
                                    _sourceCounts,
                                    std::size_t{ 0 },
                                    common::pluralText("quests.from.help", fromCount, fromCount),
                                    [this](const std::size_t option) {
                                        setSource(_sourcePlaces[option]);
                                    })) {
                                leadPointed = std::move(from);
                            }
                            const auto typeCount = index->count(_source, _type);
                            const auto typeChosen = static_cast<std::size_t>(std::ranges::find(_typeOptions, _type) - _typeOptions.begin());
                            if (auto type = drawChoice(TYPE_KEY,
                                    ImVec2(top.x, rowsTop + rowStep),
                                    typeChosen,
                                    _typeNames,
                                    _typeCounts,
                                    std::nullopt,
                                    common::pluralText("quests.type.help", typeCount, typeCount),
                                    [this](const std::size_t option) {
                                        setType(_typeOptions[option]);
                                    })) {
                                leadPointed = std::move(type);
                            }
                        }
                        if (auto heading = drawFiltersHeading(top, rowWidth)) {
                            leadPointed = std::move(heading);
                        }
                        return leadPointed;
                    },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawQuest(*index, _sections[section].quests[row]);
                    } });
        if (_list.stale()) {
            refresh(*index);
        }

        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the quests it finds, and answers how many quests of every plugin
     * and type match it, which the area list counts. Asking reads the quests the first time.
     */
    std::size_t QuestsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("QuestsView::search");
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        const auto index = _host.index();
        return index ? index->find(ALL_PLUGINS, std::nullopt, query).size() : 0;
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
        _list.markStale();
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
        _list.markStale();
    }

    void QuestsView::setType(const std::optional<int> type)
    {
        _type = type;
        _list.markStale();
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
        _shownIndex = &index;
        _shownRevision = index.revision();
        if (_source >= index.sources().size()) {
            _source = ALL_PLUGINS;
        }
        _shown = index.find(_source, _type, _list.query());
        _matchesElsewhere = _shown.empty() && !_list.query().empty() ? index.find(ALL_PLUGINS, std::nullopt, _list.query()).size() : 0;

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
        _list.setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain, toTop);
    }

    /**
     * The filters' folding heading, at the top: what they choose, "Fallout4.esm · All types", and how many quests the
     * list holds. A press folds From, Type and Options away, so more of the list fits, or opens them.
     */
    std::optional<ui::PointedRow> QuestsView::drawFiltersHeading(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto source = std::ranges::find(_sourcePlaces, _source) - _sourcePlaces.begin();
        auto text = source < static_cast<std::ptrdiff_t>(_sourceNames.size()) ? _sourceNames[static_cast<std::size_t>(source)] : std::string();
        text += " \xC2\xB7 " + (_type ? typeName(_type) : common::text("quests.heading.allTypes"));
        const auto row = controls::addFoldingRow("##questFilters", _filtersFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = std::to_string(_shown.size()), .color = colors().muted } };
            controls::drawFoldingHeading(text, pos, width, _filtersFolded, counts);
            controls::targets().add(controls::target::ROW, FILTERS_KEY, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = text, .help = common::text(_filtersFolded ? "quests.filters.helpFolded" : "quests.filters.help") };
        }
        return pointed;
    }

    /**
     * A row of a choice above the list, From or Type: the framework's dropdown of its options, each with how many
     * quests it has, and a rule after the option given, its slot kept so it lines up with the rows under it. Picking an
     * option gives its place to `pick`. The help line tells the option the ray is on in the open list.
     */
    std::optional<ui::PointedRow> QuestsView::drawChoice(const char* key, const ImVec2& pos, const std::size_t chosen, const std::vector<std::string>& names,
        const std::vector<std::string>& counts, const std::optional<std::size_t> ruleAfter, const std::string& help, const std::function<void(std::size_t)>& pick)
    {
        std::vector<std::string_view> texts(names.begin(), names.end());
        std::vector<std::string_view> details(counts.begin(), counts.end());
        auto option = chosen;
        const auto label = common::text(key);
        std::optional<std::size_t> pointedOption;
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledDropdown(label, option, texts, { .slot = ui::slotWidth(), .key = key }, { .details = details, .ruleAfter = ruleAfter }, &pointedOption) &&
            option < texts.size()) {
            pick(option);
        }
        if (pointedOption && *pointedOption < texts.size()) {
            return ui::PointedRow{ .text = label, .help = std::string(texts[*pointedOption]) };
        }
        if (ImGui::IsItemHovered()) {
            return ui::PointedRow{ .text = label, .help = help };
        }
        return std::nullopt;
    }

    /**
     * The Options' folding heading, folded at first, and while it is open its switches, each a row apart under it, on
     * as the index lists: Pip-Boy quests only and Hide control quests. A press sets it for the session through the
     * host, never saved, and the list is taken again as the index lists by it.
     */
    std::optional<ui::PointedRow> QuestsView::drawOptions(const QuestIndex& index, const ImVec2& pos, const float width, const float rowStep)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto title = common::text(OPTIONS_KEY);
        const auto row = controls::addFoldingRow("##questOptions", _optionsFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            controls::drawFoldingHeading(title, pos, width, _optionsFolded);
            controls::targets().add(controls::target::ROW, OPTIONS_KEY, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = title, .help = common::text(_optionsFolded ? "quests.options.helpFolded" : "quests.options.help") };
        }
        if (_optionsFolded) {
            return pointed;
        }

        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        auto options = index.options();
        const std::array<std::pair<const char*, bool*>, 2> switches{ { { PIP_BOY_ONLY_KEY, &options.pipBoyOnly }, { HIDE_CONTROL_KEY, &options.hideControl } } };
        for (std::size_t place = 0; place < switches.size(); ++place) {
            const auto [key, on] = switches[place];
            const auto label = common::text(key);
            ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + rowStep * static_cast<float>(place + 1)));
            if (controls::labelledSwitcher(label, *on, { .slot = ui::slotWidth(), .key = key }, offText.c_str(), onText.c_str()) && _host.setOptions) {
                _host.setOptions(options);
                _list.markStale();
            }
            if (ImGui::IsItemHovered()) {
                pointed = ui::PointedRow{ .text = label, .help = common::text(std::string(key) + ".help") };
            }
        }
        return pointed;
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
        const auto found = ui::foundIn(_list.query(), name);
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

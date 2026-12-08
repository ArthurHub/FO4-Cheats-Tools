#include "NpcSpawnView.h"

#include <algorithm>
#include <format>
#include <utility>

#include <imgui_internal.h>

#include "ActorActions.h"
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

using cheats_tools::actors::Disposition;
using cheats_tools::actors::NpcIndex;
using cheats_tools::actors::NpcSource;
using cheats_tools::actors::NpcType;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the keys of the filters' rows: their texts, and their targets
    constexpr auto FROM_KEY = "actors.from";
    constexpr auto TYPE_KEY = "actors.type";
    constexpr auto SPAWN_AS_KEY = "actors.spawnAs";
    constexpr auto FILTERS_KEY = "actors.filters";
    constexpr auto OPTIONS_KEY = "actors.options";
    constexpr auto ONE_OF_EACH_NAME_KEY = "actors.option.oneOfEachName";

    // the source the search shows its NPCs from, as the area list counts them
    constexpr std::size_t ALL_PLUGINS = 1;

    /**
     * The Type list's choice at a place: All at the first, then each type in NPC_TYPE_IDS' order.
     */
    std::optional<NpcType> typeAt(const std::size_t place)
    {
        return place == 0 ? std::nullopt : std::optional(static_cast<NpcType>(place - 1));
    }

    /**
     * An NPC's target key: its plugin and its form ID within it, as Spawn takes it.
     */
    std::string npcKey(const NpcIndex& index, const cheats_tools::actors::NpcEntry& entry)
    {
        return std::format("{}:0x{:X}", index.plugins()[entry.plugin], entry.localId);
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * The whole page in one scrolling pane, as World » Weather's: the filters' folding heading and, while it is open,
     * From, Type, Spawn as and Options, at the top as the list's lead, a rule under them; then the NPCs in their
     * sections. Before the game's data is loaded it says the NPCs are read then.
     */
    std::optional<ui::PointedRow> NpcSpawnView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto index = _host.index();
        if (!index) {
            ui::drawMutedText(common::text("actors.notReadYet"), width);
            return std::nullopt;
        }
        if (_list.stale() || _shownIndex != index || _shownRevision != index->revision()) {
            refresh(*index);
        }

        // the filters' rows stand further apart than the list's rows, as the design's, a row and a gap under the heading;
        // the rule is a gap under the last of them, or under the heading while it is folded
        const float rowStep = look().controlHeight + look().space2 * 2.0f;
        const float filtersTop = look().controlHeight + look().space2;
        // From, Type, Spawn as and the Options heading, and its switch while it is open
        const float filterRows = _optionsFolded ? 4.0f : 5.0f;
        const float ruleTop = _filtersFolded ? rowStep : filtersTop + rowStep * filterRows;
        // the pane reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other pages'
        auto pointed = ui::drawSectionedList(_list,
            { .id = "NpcRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "actors.section",
                .empty = _matchesElsewhere > 0 ? common::pluralText("actors.matchesElsewhere", _matchesElsewhere, _matchesElsewhere)
                                               : common::text(_list.query().empty() ? "actors.nothingHere" : "actors.nothingMatches"),
                .leadHeight = ruleTop + look().frameBorderSize + look().space2,
                .lead =
                    [&](float, float) {
                        const auto top = ImGui::GetCursorScreenPos();
                        const float rowWidth = controls::rowWidth();
                        ImGui::GetWindowDrawList()->AddLine(ImVec2(top.x, top.y + ruleTop), ImVec2(top.x + rowWidth, top.y + ruleTop), colors().rule, look().frameBorderSize);
                        std::optional<ui::PointedRow> leadPointed;
                        if (!_filtersFolded) {
                            const float rowsTop = top.y + filtersTop;
                            if (auto spawnAs = drawSpawnAs(ImVec2(top.x, rowsTop + rowStep * 2.0f))) {
                                leadPointed = std::move(spawnAs);
                            }
                            if (auto options = drawOptions(*index, ImVec2(top.x, rowsTop + rowStep * 3.0f), rowWidth, rowStep)) {
                                leadPointed = std::move(options);
                            }
                            const auto fromCount = index->count(_source, std::nullopt);
                            const auto fromHelp = common::pluralText("actors.from.help", fromCount, fromCount);
                            if (auto from = drawChoice(FROM_KEY, ImVec2(top.x, rowsTop), _source, _sourcePlaces, _sourceNames, _sourceCounts, ALL_PLUGINS, fromHelp)) {
                                leadPointed = std::move(from);
                            }
                            const auto typeCount = index->count(_source, typeAt(_type));
                            const auto typeHelp = common::pluralText("actors.type.help", typeCount, typeCount);
                            if (auto type = drawChoice(TYPE_KEY, ImVec2(top.x, rowsTop + rowStep), _type, _typePlaces, _typeNames, _typeCounts, std::nullopt, typeHelp)) {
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
                        return drawNpc(*index, _sections[section].npcs[row]);
                    } });
        if (_list.stale()) {
            refresh(*index);
        }

        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the NPCs it finds, and answers how many NPCs of every plugin
     * match it, which the area list counts. Asking reads the NPCs the first time.
     */
    std::size_t NpcSpawnView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("NpcSpawnView::search");
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        const auto index = _host.index();
        return index ? index->find(ALL_PLUGINS, std::nullopt, query).size() : 0;
    }

    /**
     * The page is shown: the Common NPCs file is read again, so a hand edit shows; opened by a search, the page shows
     * what it found in every plugin and type, as the area list counted it.
     */
    void NpcSpawnView::shown(const bool searching)
    {
        if (_host.reloadCommon) {
            _host.reloadCommon();
        }
        if (searching) {
            _source = ALL_PLUGINS;
            _type = 0;
        }
        _list.markStale();
    }

    void NpcSpawnView::setSource(const std::size_t source)
    {
        _source = source;
        _list.markStale();
    }

    void NpcSpawnView::setType(const std::optional<NpcType> type)
    {
        _type = type ? static_cast<std::size_t>(*type) + 1 : 0;
        _list.markStale();
    }

    std::vector<std::string> NpcSpawnView::sectionNames() const
    {
        std::vector<std::string> names;
        for (const auto& section : _sections) {
            names.push_back(section.name);
        }
        return names;
    }

    /**
     * A type's name in the Type list, All for none.
     */
    std::string NpcSpawnView::typeName(const std::optional<NpcType> type) const
    {
        return type ? common::text("actors.type." + std::string(cheats_tools::actors::npcTypeId(*type))) : common::text("actors.type.all");
    }

    /**
     * Takes the list's NPCs again, its sections, and the From and Type lists' texts: each source with how many NPCs it
     * has of the type, each type with how many the source has of it. Each list shows its first ones (Common NPCs and
     * All plugins; All), the chosen one and those with NPCs. A source the index does not have is the first.
     */
    void NpcSpawnView::refresh(const NpcIndex& index)
    {
        _shownIndex = &index;
        _shownRevision = index.revision();
        if (_source >= index.sources().size()) {
            _source = 0;
        }
        const auto type = typeAt(_type);
        _shown = index.find(_source, type, _list.query());
        buildSections(index);
        // one section has its name over its NPCs, and does not fold
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            sections.push_back({ .id = section.key, .name = section.name, .count = section.npcs.size(), .rows = section.npcs.size() });
        }
        _list.setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain);
        _matchesElsewhere = _sections.empty() && !_list.query().empty() ? index.find(ALL_PLUGINS, std::nullopt, _list.query()).size() : 0;

        _sourceNames.clear();
        _sourceCounts.clear();
        _sourcePlaces.clear();
        for (std::size_t place = 0; place < index.sources().size(); ++place) {
            const auto& source = index.sources()[place];
            const auto count = index.count(place, type);
            if (place <= ALL_PLUGINS || place == _source || count > 0) {
                _sourcePlaces.push_back(place);
            }
            switch (source.kind) {
            case NpcSource::Kind::Common:
                _sourceNames.push_back(common::text("actors.source.common"));
                break;
            case NpcSource::Kind::AllPlugins:
                _sourceNames.push_back(common::text("actors.source.all"));
                break;
            default:
                _sourceNames.push_back(index.plugins()[source.plugin]);
            }
            _sourceCounts.push_back(std::to_string(count));
        }

        _typeNames.clear();
        _typeCounts.clear();
        _typePlaces.clear();
        for (std::size_t place = 0; place <= cheats_tools::actors::NPC_TYPE_IDS.size(); ++place) {
            const auto count = index.count(_source, typeAt(place));
            _typeNames.push_back(typeName(typeAt(place)));
            _typeCounts.push_back(std::to_string(count));
            if (place == 0 || place == _type || count > 0) {
                _typePlaces.push_back(place);
            }
        }
    }

    /**
     * The sections of the list: the Common NPCs by their groups, in the file's order, each narrowed by the type; any
     * other source by type with Type All, or the one type chosen. A section with no NPCs is left out.
     */
    void NpcSpawnView::buildSections(const NpcIndex& index)
    {
        _sections.clear();
        const auto type = typeAt(_type);
        if (index.sources()[_source].kind == NpcSource::Kind::Common) {
            auto groups = index.findCommon(type, _list.query());
            for (std::size_t group = 0; group < groups.size(); ++group) {
                if (!groups[group].empty()) {
                    _sections.push_back({ .key = "group:" + std::to_string(group), .name = index.commonGroups()[group].name, .npcs = std::move(groups[group]) });
                }
            }
            return;
        }
        if (type) {
            if (!_shown.empty()) {
                _sections.push_back({ .key = std::string(cheats_tools::actors::npcTypeId(*type)), .name = typeName(type), .npcs = _shown });
            }
            return;
        }
        for (std::size_t place = 1; place <= cheats_tools::actors::NPC_TYPE_IDS.size(); ++place) {
            const auto of = typeAt(place);
            std::vector<std::size_t> npcs;
            std::ranges::copy_if(_shown, std::back_inserter(npcs), [&](const std::size_t npc) {
                return index.entries()[npc].type == *of;
            });
            if (!npcs.empty()) {
                _sections.push_back({ .key = std::string(cheats_tools::actors::npcTypeId(*of)), .name = typeName(of), .npcs = std::move(npcs) });
            }
        }
    }

    /**
     * The filters' folding heading, at the top: what they choose, "Common NPCs · as foes" or "Fallout4.esm · Robots ·
     * default", and how many NPCs the list holds. A press folds From, Type, Spawn as and Options away, so more of the
     * list fits, or opens them.
     */
    std::optional<ui::PointedRow> NpcSpawnView::drawFiltersHeading(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        auto text = _source < _sourceNames.size() ? _sourceNames[_source] : std::string();
        if (_type != 0) {
            text += " \xC2\xB7 " + typeName(typeAt(_type));
        }
        text += " \xC2\xB7 " + common::text("actors.heading." + std::string(cheats_tools::actors::dispositionId(_disposition)));
        const auto row = controls::addFoldingRow("##filters", _filtersFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = std::to_string(_shown.size()), .color = colors().muted } };
            controls::drawFoldingHeading(text, pos, width, _filtersFolded, counts);
            controls::targets().add(controls::target::ROW, FILTERS_KEY, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = text, .help = common::text(_filtersFolded ? "actors.filters.helpFolded" : "actors.filters.help") };
        }
        return pointed;
    }

    /**
     * A row of a choice above the list, From or Type: the framework's dropdown of the options of the places
     * given, each with how many NPCs it has, and a rule after the option given, its slot kept so it lines up with the
     * rows under it. The texts are by place. Picking an option takes the list's NPCs again. The help line tells the
     * option the ray is on in the open list.
     */
    std::optional<ui::PointedRow> NpcSpawnView::drawChoice(const char* key, const ImVec2& pos, std::size_t& chosen, const std::vector<std::size_t>& places,
        const std::vector<std::string>& names, const std::vector<std::string>& counts, const std::optional<std::size_t> ruleAfter, const std::string& help)
    {
        std::vector<std::string_view> texts;
        std::vector<std::string_view> details;
        std::size_t option = places.size();
        std::optional<std::size_t> rule;
        for (const auto place : places) {
            if (place == chosen) {
                option = texts.size();
            }
            if (ruleAfter && place == *ruleAfter) {
                rule = texts.size();
            }
            texts.emplace_back(names[place]);
            details.emplace_back(counts[place]);
        }
        const auto label = common::text(key);
        std::optional<std::size_t> pointedOption;
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledDropdown(label, option, texts, { .slot = ui::slotWidth(), .key = key }, { .details = details, .ruleAfter = rule }, &pointedOption) &&
            option < places.size()) {
            chosen = places[option];
            _list.markStale();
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
     * Spawn as, Mods Config's choice stepper of Ally, Default and Foe: the disposition every row of the page spawns
     * with, an option of the action and not a filter, so the list stays as it is. Default at first, kept while the game
     * runs.
     */
    std::optional<ui::PointedRow> NpcSpawnView::drawSpawnAs(const ImVec2& pos)
    {
        std::array<std::string, 3> names;
        std::array<std::string_view, 3> texts;
        for (std::size_t place = 0; place < names.size(); ++place) {
            names[place] = common::text("actors.spawnAs." + std::string(cheats_tools::actors::DISPOSITION_IDS[place]));
            texts[place] = names[place];
        }
        const auto label = common::text(SPAWN_AS_KEY);
        auto chosen = static_cast<std::size_t>(_disposition);
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledStepper(label, chosen, texts, { .slot = ui::slotWidth(), .key = SPAWN_AS_KEY }) && chosen < texts.size()) {
            _disposition = static_cast<Disposition>(chosen);
        }
        if (ImGui::IsItemHovered()) {
            return ui::PointedRow{ .text = label, .help = common::text("actors.spawnAs.help") };
        }
        return std::nullopt;
    }

    /**
     * The Options' folding heading, folded at first, and while it is open One NPC of each name's switch, a row apart
     * under it, on as the index lists. A press sets it for the session through the host, never saved, and the list is
     * taken again as the index lists by it.
     */
    std::optional<ui::PointedRow> NpcSpawnView::drawOptions(const NpcIndex& index, const ImVec2& pos, const float width, const float rowStep)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto title = common::text(OPTIONS_KEY);
        const auto row = controls::addFoldingRow("##options", _optionsFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            controls::drawFoldingHeading(title, pos, width, _optionsFolded);
            controls::targets().add(controls::target::ROW, OPTIONS_KEY, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = title, .help = common::text(_optionsFolded ? "actors.options.helpFolded" : "actors.options.help") };
        }
        if (_optionsFolded) {
            return pointed;
        }

        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        bool on = index.options().oneOfEachName;
        const auto label = common::text(ONE_OF_EACH_NAME_KEY);
        ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + rowStep));
        if (controls::labelledSwitcher(label, on, { .slot = ui::slotWidth(), .key = ONE_OF_EACH_NAME_KEY }, offText.c_str(), onText.c_str()) && _host.setOneOfEachName) {
            _host.setOneOfEachName(on);
            _list.markStale();
        }
        if (ImGui::IsItemHovered()) {
            pointed = ui::PointedRow{ .text = label, .help = common::text(std::string(ONE_OF_EACH_NAME_KEY) + ".help") };
        }
        return pointed;
    }

    /**
     * An NPC's row: its name, the Unique tag on a unique NPC, and the amount control, a slider from 1 to 10, at 1 at
     * first, with Spawn in its value's place. A press on Spawn spawns the amount with Spawn as's disposition. The help line says a unique NPC's spawn is a copy, a
     * leveled one's variant is the game's, how many records share its name while one of each is listed, how it spawns
     * and its plugin.
     */
    std::optional<ui::PointedRow> NpcSpawnView::drawNpc(const NpcIndex& index, const std::size_t npc)
    {
        std::optional<ui::PointedRow> pointed;
        const auto& entry = index.entries()[npc];
        const auto key = npcKey(index, entry);
        const auto found = ui::foundIn(_list.query(), entry.name);
        const auto tag = entry.unique ? common::text("actors.tag.unique") : std::string();
        auto& stop = _amounts[npc];
        const ui::RowFavorite favorite{ .action = SPAWN,
            .params = { { "npc", actions::FormRef{ .plugin = index.plugins()[entry.plugin], .localId = entry.localId } },
                { "count", SPAWN_STOPS[(std::min)(stop, SPAWN_STOPS.size() - 1)] },
                { "as", std::string(cheats_tools::actors::dispositionId(_disposition)) } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = entry.name,
                .stops = SPAWN_STOPS,
                .buttonText =
                    [](const int amount) {
                        return common::formatText("actors.spawn.button", amount);
                    },
                .mark = _resultNpc == npc ? _result.mark() : controls::Mark::None,
                .found = found,
                .tag = tag,
                .favorite = &favorite },
            stop);
        if (_resultNpc == npc) {
            _result.follow(drawn.hovered);
        }
        if (drawn.pressed) {
            auto params = favorite.params;
            params["count"] = *drawn.pressed;
            _host.run(SPAWN, params, [this, npc](const actions::ActionResult& result) {
                _result.set(result);
                _resultNpc = npc;
            });
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            std::vector<std::string> parts;
            if (entry.unique) {
                parts.push_back(common::text("actors.row.unique"));
            } else if (entry.leveled) {
                parts.push_back(common::text("actors.row.leveled"));
            }
            if (index.options().oneOfEachName) {
                if (const auto same = index.sameNameCount(npc); same > 1) {
                    parts.push_back(common::pluralText("actors.row.sameName", same - 1, same - 1));
                }
            }
            const auto as = common::text("actors.as." + std::string(cheats_tools::actors::dispositionId(_disposition)));
            parts.push_back(entry.unique ? common::formatText("actors.row.fromUnique", index.plugins()[entry.plugin])
                                         : common::formatText("actors.row.from", as, index.plugins()[entry.plugin]));
            std::string help;
            for (const auto& part : parts) {
                help += (help.empty() ? "" : " ") + part;
            }
            ui::PointedRow pointedRow{ .text = entry.name, .help = std::move(help) };
            if (_resultNpc == npc) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }
}

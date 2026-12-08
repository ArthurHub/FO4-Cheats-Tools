#include "ItemBrowserView.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <set>
#include <utility>

#include <imgui_internal.h>

#include "ItemActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Choices.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Sliders.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/imgui/controls/TextInputs.h"
#include "core/perf/Perf.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::items::ItemIndex;
using cheats_tools::items::ItemSource;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;
    using cheats_tools::ui::slotWidth;

    // the keys of the filters' rows: their texts, and their targets
    constexpr auto FROM_KEY = "items.from";
    constexpr auto TYPE_KEY = "items.type";
    constexpr auto EACH_KEY = "items.each";
    constexpr auto FILTERS_KEY = "items.filters";
    constexpr auto OPTIONS_KEY = "items.options";

    /**
     * An option's switch under Options: the option, and its text's key, `.help` after it for its help.
     */
    struct OptionRow
    {
        cheats_tools::areas::items::BrowserOption option;
        const char* key;
    };

    constexpr std::array OPTION_ROWS{ OptionRow{ cheats_tools::areas::items::BrowserOption::ObtainableOnly, "items.option.obtainableOnly" },
        OptionRow{ cheats_tools::areas::items::BrowserOption::CollapseSameNames, "items.option.collapseSameNames" } };
    constexpr std::size_t OPTION_COUNT = OPTION_ROWS.size();

    // a group's name in the Type list stands in from its type's
    constexpr auto GROUP_INDENT = "    ";

    /**
     * An item's target key: its plugin and its form ID within it, as Add takes it.
     */
    std::string itemKey(const ItemIndex& index, const cheats_tools::items::ItemEntry& entry)
    {
        return std::format("{}:0x{:X}", index.plugins()[entry.plugin].name, index.localId(entry));
    }

    /**
     * A text with its first letter in lower case, as a type's name inside a sentence: "Fallout4.esm's weapons".
     */
    std::string lowerFirst(std::string text)
    {
        if (!text.empty() && text[0] >= 'A' && text[0] <= 'Z') {
            text[0] = static_cast<char>(text[0] + ('a' - 'A'));
        }
        return text;
    }

    /**
     * The items of a list that a test keeps, in its order.
     */
    template <typename Keep>
    std::vector<std::size_t> filtered(const std::vector<std::size_t>& items, const Keep& keep)
    {
        std::vector<std::size_t> kept;
        std::ranges::copy_if(items, std::back_inserter(kept), keep);
        return kept;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The whole page in one scrolling pane, as World » Weather's: the filters' folding heading and, while it is open,
     * From, Type, Each of the n listed and Options, at the top as the list's lead, a rule under them; then the items in
     * their sections. Before the game's data is loaded it says the items are read then.
     */
    std::optional<ui::PointedRow> ItemBrowserView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto index = _host.index();
        if (!index) {
            ui::drawMutedText(common::text("items.notReadYet"), width);
            return std::nullopt;
        }
        if (_list.stale() || _shownIndex != index || _shownRevision != index->revision()) {
            refresh(*index);
        }

        // the filters' rows stand further apart than the list's rows, as the design's, a row and a gap under the heading;
        // the rule is a gap under the last of them, or under the heading while it is folded
        const float rowStep = look().controlHeight + look().space2 * 2.0f;
        const float filtersTop = look().controlHeight + look().space2;
        // From, Type, Each of the n listed and the Options heading, and its switches while it is open
        const float filterRows = _optionsFolded ? 4.0f : 4.0f + static_cast<float>(OPTION_COUNT);
        const float ruleTop = _filtersFolded ? rowStep : filtersTop + rowStep * filterRows;
        // the row whose exact amount is typed is drawn wherever it is, as its text input needs
        std::optional<ui::ListRow> typed;
        if (_typedSection && _typedItem && *_typedSection < _sections.size()) {
            const auto& items = _sections[*_typedSection].items;
            if (const auto at = std::ranges::find(items, *_typedItem); at != items.end()) {
                typed = ui::ListRow{ *_typedSection, static_cast<std::size_t>(at - items.begin()) };
            }
        }
        // the pane reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other pages'
        auto pointed = ui::drawSectionedList(_list,
            { .id = "ItemRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "items.section",
                .empty = _matchesElsewhere > 0 ? common::pluralText("items.matchesElsewhere", _matchesElsewhere, _matchesElsewhere)
                                               : common::text(_list.query().empty() ? "items.nothingHere" : "items.nothingMatches"),
                .leadHeight = ruleTop + look().frameBorderSize + look().space2,
                .lead =
                    [&](float, float) {
                        const auto top = ImGui::GetCursorScreenPos();
                        const float rowWidth = controls::rowWidth();
                        ImGui::GetWindowDrawList()->AddLine(ImVec2(top.x, top.y + ruleTop), ImVec2(top.x + rowWidth, top.y + ruleTop), colors().rule, look().frameBorderSize);
                        std::optional<ui::PointedRow> leadPointed;
                        if (!_filtersFolded) {
                            const float rowsTop = top.y + filtersTop;
                            if (auto each = drawEach(*index, ImVec2(top.x, rowsTop + rowStep * 2.0f))) {
                                leadPointed = std::move(each);
                            }
                            if (auto options = drawOptions(*index, ImVec2(top.x, rowsTop + rowStep * 3.0f), rowWidth, rowStep)) {
                                leadPointed = std::move(options);
                            }
                            const auto fromCount = index->count(_source, 0);
                            const auto fromHelp = common::pluralText("items.from.help", fromCount, fromCount);
                            if (auto from = drawChoice(FROM_KEY, ImVec2(top.x, rowsTop), _source, _sourcePlaces, _sourceNames, _sourceCounts, _sourceLeads, 0, fromHelp)) {
                                leadPointed = std::move(from);
                            }
                            const auto typeCount = index->count(_source, _filter);
                            const auto typeHelp = common::pluralText("items.type.help", typeCount, typeCount);
                            if (auto type = drawChoice(TYPE_KEY,
                                    ImVec2(top.x, rowsTop + rowStep),
                                    _filter,
                                    _filterPlaces,
                                    _filterNames,
                                    _filterCounts,
                                    _filterLeads,
                                    std::nullopt,
                                    typeHelp)) {
                                leadPointed = std::move(type);
                            }
                        }
                        if (auto heading = drawFiltersHeading(top, rowWidth)) {
                            leadPointed = std::move(heading);
                        }
                        return leadPointed;
                    },
                .pinned = typed,
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawItem(*index, section, _sections[section].items[row]);
                    } });
        if (_list.stale()) {
            refresh(*index);
        }

        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the items it finds, and answers how many items of the whole load
     * order match it, which the area list counts. Asking reads the items the first time.
     */
    std::size_t ItemBrowserView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("ItemBrowserView::search");
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        const auto index = _host.index();
        return index ? index->find(0, 0, query).size() : 0;
    }

    /**
     * Opened by a search, the browser shows what it found in every plugin and type, as the area list counted it.
     */
    void ItemBrowserView::shown(const bool searching)
    {
        if (searching) {
            _source = 0;
            _filter = 0;
        }
        _list.markStale();
    }

    void ItemBrowserView::setSource(const std::size_t source)
    {
        _source = source;
        _list.markStale();
    }

    void ItemBrowserView::setFilter(const std::size_t filter)
    {
        _filter = filter;
        _list.markStale();
    }

    /**
     * Takes the list's items again, and the From and Type lists' texts: each source with how many items it has of the
     * type and a plugin's load-order index, each type and group with how many the source has of it. Each list shows
     * its first, the chosen one and those with items. A source or a type the index does not have is the first.
     */
    void ItemBrowserView::refresh(const ItemIndex& index)
    {
        _shownIndex = &index;
        _shownRevision = index.revision();
        if (_source >= index.sources().size()) {
            _source = 0;
        }
        if (_filter >= index.filters().size()) {
            _filter = 0;
        }
        _shown = index.find(_source, _filter, _list.query());
        buildSections(index);
        // one section has its name over its items, and does not fold
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            sections.push_back({ .id = section.key, .name = section.name, .count = section.count, .rows = section.items.size(), .depth = section.depth });
        }
        _list.setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain);
        _matchesElsewhere = _shown.empty() && !_list.query().empty() ? index.find(0, 0, _list.query()).size() : 0;

        _sourceNames.clear();
        _sourceCounts.clear();
        _sourceLeads.clear();
        _sourcePlaces.clear();
        for (std::size_t place = 0; place < index.sources().size(); ++place) {
            const auto& source = index.sources()[place];
            if (place == 0 || place == _source || index.count(place, _filter) > 0) {
                _sourcePlaces.push_back(place);
            }
            if (source.kind == ItemSource::Kind::AllPlugins) {
                _sourceNames.push_back(common::text("items.source.all"));
                _sourceLeads.emplace_back();
            } else {
                const auto& plugin = index.plugins()[source.plugin];
                _sourceNames.push_back(plugin.name);
                _sourceLeads.push_back(plugin.light ? std::format("FE:{:03X}", plugin.index) : std::format("{:02X}", plugin.index));
            }
            _sourceCounts.push_back(std::to_string(index.count(place, _filter)));
        }

        _filterNames.clear();
        _filterCounts.clear();
        _filterPlaces.clear();
        // no lead, so the chosen type shows no check, as From's plugins show their load-order index
        _filterLeads.assign(index.filters().size(), std::string());
        for (std::size_t place = 0; place < index.filters().size(); ++place) {
            const auto& filter = index.filters()[place];
            if (!filter.type) {
                _filterNames.push_back(common::text("items.type.all"));
            } else if (filter.group) {
                _filterNames.push_back(GROUP_INDENT + common::text("items.group." + index.groups()[*filter.group].id));
            } else {
                _filterNames.push_back(common::text("items.type." + std::string(cheats_tools::items::itemTypeId(*filter.type))));
            }
            _filterCounts.push_back(std::to_string(index.count(_source, place)));
            if (place == 0 || place == _filter || index.count(_source, place) > 0) {
                _filterPlaces.push_back(place);
            }
        }
    }

    /**
     * A row of a choice above the list, From or Type: the framework's dropdown of the options of the places
     * given, each with how many items it has, a lead before it where it has one, and a rule after the option given, its
     * slot kept so it lines up with the rows under it. The texts are by place. Picking an option takes the list's items
     * again. The help line tells the option the ray is on in the open list.
     */
    std::optional<ui::PointedRow> ItemBrowserView::drawChoice(const char* key, const ImVec2& pos, std::size_t& chosen, const std::vector<std::size_t>& places,
        const std::vector<std::string>& names, const std::vector<std::string>& counts, const std::vector<std::string>& leads, const std::optional<std::size_t> ruleAfter,
        const std::string& help)
    {
        std::vector<std::string_view> texts;
        std::vector<std::string_view> details;
        std::vector<std::string_view> leadTexts;
        std::size_t option = places.size();
        for (const auto place : places) {
            if (place == chosen) {
                option = texts.size();
            }
            texts.emplace_back(names[place]);
            details.emplace_back(place < counts.size() ? counts[place] : std::string_view());
            if (!leads.empty()) {
                leadTexts.emplace_back(place < leads.size() ? leads[place] : std::string_view());
            }
        }
        const auto label = common::text(key);
        std::optional<std::size_t> pointedOption;
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledDropdown(label,
                option,
                texts,
                { .slot = ui::slotWidth(), .key = key },
                { .details = details, .leads = leadTexts, .ruleAfter = ruleAfter },
                &pointedOption) &&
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
     * Each of the n listed: its name counts the items the list shows, and its amount control, a slider over its stops
     * with Add n each in the value's place, adds that amount of every one of them through Add each. Disabled with none
     * listed, or more than Add each takes at once, which the help line says.
     */
    std::optional<ui::PointedRow> ItemBrowserView::drawEach(const ItemIndex& index, const ImVec2& pos)
    {
        std::optional<ui::PointedRow> pointed;
        const auto listed = _shown.size();
        const bool enabled = listed > 0 && listed <= MAX_ADD_EACH;
        const auto label = common::formatText("items.each.name", listed);
        const auto sourceId = _source == 0 ? std::string("all") : index.plugins()[index.sources()[_source].plugin].name;
        const ui::RowFavorite favorite{ .action = ADD_EACH,
            .params = { { "source", sourceId },
                { "type", index.filterId(_filter) },
                { "query", _list.query().text() },
                { "count", EACH_STOPS[(std::min)(_eachStop, EACH_STOPS.size() - 1)] } } };
        const auto drawn = ui::drawActionRow(pos,
            { .key = EACH_KEY,
                .label = label,
                .stops = EACH_STOPS,
                .buttonText =
                    [](const int amount) {
                        return common::formatText("items.each.button", amount);
                    },
                .enabled = enabled,
                .mark = _eachResult.mark(),
                .favorite = &favorite },
            _eachStop);
        if (drawn.pressed) {
            auto params = favorite.params;
            params["count"] = *drawn.pressed;
            _host.run(ADD_EACH, params, [this](const actions::ActionResult& result) {
                _eachResult.set(result);
            });
        }
        _eachResult.follow(drawn.hovered);
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            std::string help;
            if (listed == 0) {
                help = common::text("items.each.helpNone");
            } else if (listed > MAX_ADD_EACH) {
                help = common::formatText("items.each.helpTooMany", listed, MAX_ADD_EACH);
            } else {
                std::string typeName = _filter < _filterNames.size() ? _filterNames[_filter] : std::string();
                typeName.erase(0, typeName.find_first_not_of(' '));
                typeName = _filter == 0 ? common::text("items.each.items") : lowerFirst(typeName);
                help = _source == 0 ? common::formatText("items.each.helpAll", typeName, MAX_ADD_EACH)
                                    : common::formatText("items.each.help", _sourceNames[_source], typeName, MAX_ADD_EACH);
            }
            ui::PointedRow pointedRow{ .text = label, .help = help };
            _eachResult.tell(pointedRow);
            pointed = std::move(pointedRow);
        }
        return pointed;
    }

    /**
     * The sections of the list, by the source and the type, one level below the Type list's choice and two at most: by
     * type with Type All, each type with groups by group; by group with a type chosen and Other for the items in none of
     * its groups, each group with subgroups (ItemParts) by subgroup; by subgroup with a group chosen, or the group alone where it has none. A
     * section with no items is left out.
     */
    void ItemBrowserView::buildSections(const ItemIndex& index)
    {
        _sections.clear();
        const auto& by = index.filters()[_filter];
        const auto groupName = [&](const std::size_t group) {
            return common::text("items.group." + index.groups()[group].id);
        };
        const auto typeGroups = [&](const cheats_tools::items::ItemType type) {
            std::uint64_t bits = 0;
            for (std::size_t group = 0; group < index.groups().size(); ++group) {
                if (index.groups()[group].type == type) {
                    bits |= 1ull << group;
                }
            }
            return bits;
        };
        // the subgroups of a group of a type, or of the items of a type in none of its groups
        const auto schemeOf = [&](const cheats_tools::items::ItemType type, const std::optional<std::size_t> group) {
            return cheats_tools::items::partSchemeOf(type, group ? std::string_view(index.groups()[*group].id) : std::string_view());
        };
        // a type's or a group's items, by group and Other: sections under the one given, or of their own at the top
        const auto addGroups = [&](const cheats_tools::items::ItemType type, const std::vector<std::size_t>& items, const int depth, const std::string& prefix) {
            const auto bits = typeGroups(type);
            for (std::size_t group = 0; group < index.groups().size(); ++group) {
                if ((bits >> group & 1) == 0) {
                    continue;
                }
                auto inGroup = filtered(items, [&](const std::size_t item) {
                    return (index.entries()[item].groups >> group & 1) != 0;
                });
                if (depth == 0) {
                    addSplit(index, index.groups()[group].id, groupName(group), std::move(inGroup), schemeOf(type, group));
                } else {
                    addSection(depth, prefix + index.groups()[group].id, groupName(group), std::move(inGroup));
                }
            }
            auto other = filtered(items, [&](const std::size_t item) {
                return (index.entries()[item].groups & bits) == 0;
            });
            if (depth == 0) {
                addSplit(index, "other", common::text("items.section.other"), std::move(other), schemeOf(type, std::nullopt));
            } else {
                addSection(depth, prefix + "other", common::text("items.section.other"), std::move(other));
            }
        };

        if (!by.type) {
            for (const auto type : cheats_tools::items::ITEM_TYPES) {
                const std::string id(cheats_tools::items::itemTypeId(type));
                auto items = filtered(_shown, [&](const std::size_t item) {
                    return index.entries()[item].type == type;
                });
                if (items.empty()) {
                    continue;
                }
                if (typeGroups(type) == 0) {
                    addSection(0, id, common::text("items.type." + id), std::move(items));
                    continue;
                }
                _sections.push_back({ .key = id, .name = common::text("items.type." + id), .count = items.size() });
                addGroups(type, items, 1, id + "/");
            }
        } else if (by.group) {
            const auto& group = index.groups()[*by.group];
            if (const auto scheme = schemeOf(*by.type, by.group)) {
                const auto parts = cheats_tools::items::partIds(*scheme);
                for (std::size_t part = 0; part < parts.size(); ++part) {
                    addSection(0, group.id + "/" + std::string(parts[part]), common::text("items.part." + std::string(parts[part])), filtered(_shown, [&](const std::size_t item) {
                        return cheats_tools::items::partOf(*scheme, index.entries()[item]) == part;
                    }));
                }
            } else {
                addSection(0, group.id, groupName(*by.group), _shown);
            }
        } else {
            addGroups(*by.type, _shown, 0, {});
        }
    }

    /**
     * Adds a section of items at a depth, with how many it has; none where it has no items.
     */
    void ItemBrowserView::addSection(const int depth, std::string key, std::string name, std::vector<std::size_t> items)
    {
        if (!items.empty()) {
            const auto count = items.size();
            _sections.push_back({ .key = std::move(key), .name = std::move(name), .items = std::move(items), .count = count, .depth = depth });
        }
    }

    /**
     * Adds a top section of items, split in sections under it by subgroup where a scheme is given, each subgroup's key
     * `<key>/<id>`; none where it has no items.
     */
    void ItemBrowserView::addSplit(const ItemIndex& index, std::string key, std::string name, std::vector<std::size_t> items,
        const std::optional<cheats_tools::items::PartScheme> scheme)
    {
        if (!scheme || items.empty()) {
            addSection(0, std::move(key), std::move(name), std::move(items));
            return;
        }
        _sections.push_back({ .key = key, .name = std::move(name), .count = items.size() });
        const auto parts = cheats_tools::items::partIds(*scheme);
        for (std::size_t part = 0; part < parts.size(); ++part) {
            addSection(1, key + "/" + std::string(parts[part]), common::text("items.part." + std::string(parts[part])), filtered(items, [&](const std::size_t item) {
                return cheats_tools::items::partOf(*scheme, index.entries()[item]) == part;
            }));
        }
    }

    /**
     * The filters' folding heading, at the top: what they choose, "Fallout4.esm · Weapons", and how many items the
     * list holds. A press folds From, Type and Each of the n listed away, so more of the list fits, or opens them.
     */
    std::optional<ui::PointedRow> ItemBrowserView::drawFiltersHeading(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        std::string typeName = _filter < _filterNames.size() ? _filterNames[_filter] : std::string();
        typeName.erase(0, typeName.find_first_not_of(' '));
        const auto text = std::format("{} \xC2\xB7 {}", _source < _sourceNames.size() ? _sourceNames[_source] : std::string(), typeName);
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
            pointed = ui::PointedRow{ .text = text, .help = common::text(_filtersFolded ? "items.filters.helpFolded" : "items.filters.help") };
        }
        return pointed;
    }

    /**
     * The Options' folding heading, folded at first, and while it is open a switch for each option, a row apart under
     * it, on as the index lists. A press sets the option for the session through the host, never saved, and the list
     * is taken again as the index lists by it.
     */
    std::optional<ui::PointedRow> ItemBrowserView::drawOptions(const ItemIndex& index, const ImVec2& pos, const float width, const float rowStep)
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
            pointed = ui::PointedRow{ .text = title, .help = common::text(_optionsFolded ? "items.options.helpFolded" : "items.options.help") };
        }
        if (_optionsFolded) {
            return pointed;
        }

        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        for (std::size_t place = 0; place < OPTION_ROWS.size(); ++place) {
            const auto& option = OPTION_ROWS[place];
            bool on = option.option == BrowserOption::ObtainableOnly ? index.options().obtainableOnly : index.options().collapseSameNames;
            const auto label = common::text(option.key);
            ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + rowStep * static_cast<float>(place + 1)));
            if (controls::labelledSwitcher(label, on, { .slot = ui::slotWidth(), .key = option.key }, offText.c_str(), onText.c_str()) && _host.setOption) {
                _host.setOption(option.option, on);
                _list.markStale();
            }
            if (ImGui::IsItemHovered()) {
                pointed = ui::PointedRow{ .text = label, .help = common::text(std::string(option.key) + ".help") };
            }
        }
        return pointed;
    }

    /**
     * An item's row: its name, and the amount control, a slider over the stops with Add in its value's place. A press on
     * Add adds the amount; a long press on it types an exact amount, which Done adds. The help line has the plugin and
     * how many the player has.
     */
    std::optional<ui::PointedRow> ItemBrowserView::drawItem(const ItemIndex& index, const std::size_t section, const std::size_t item)
    {
        std::optional<ui::PointedRow> pointed;
        const auto& entry = index.entries()[item];
        const auto key = itemKey(index, entry);
        const auto found = ui::foundIn(_list.query(), index.name(item));
        auto& amount = _amounts[item];
        const ui::RowFavorite favorite{ .action = ADD,
            .params = { { "item", actions::FormRef{ .plugin = index.plugins()[entry.plugin].name, .localId = index.localId(entry) } },
                { "count", AMOUNT_STOPS[(std::min)(amount, AMOUNT_STOPS.size() - 1)] } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = index.name(item),
                .stops = AMOUNT_STOPS,
                .buttonText =
                    [](const int amount) {
                        return common::formatText("items.add.button", amount);
                    },
                .exactAmount = true,
                .mark = _resultItem == item ? _result.mark() : controls::Mark::None,
                .found = found,
                .favorite = &favorite },
            amount);
        if (drawn.typing) {
            _typedSection = section;
            _typedItem = item;
        } else if (_typedItem == item && _typedSection == section) {
            _typedSection.reset();
            _typedItem.reset();
        }
        if (_resultItem == item) {
            _result.follow(drawn.hovered);
        }
        if (drawn.pressed) {
            add(index, item, *drawn.pressed);
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            const int have = _host.inventoryCount(entry.formId);
            const auto haveText = have > 0 ? common::formatText("items.row.have", have) : common::text("items.row.none");
            auto help = common::formatText("items.row.help", haveText, index.plugins()[entry.plugin].name);
            if (index.options().collapseSameNames) {
                if (const auto same = index.sameNameCount(item, _source, _filter); same > 1) {
                    help += " " + common::pluralText("items.row.sameName", same - 1, same - 1);
                }
            }
            ui::PointedRow pointedRow{ .text = std::string(index.name(item)), .help = std::move(help) };
            if (_resultItem == item) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }

    /**
     * Adds an amount of an item through the host's runner, as a press does, and keeps the result with its row.
     */
    void ItemBrowserView::add(const ItemIndex& index, const std::size_t item, const int count)
    {
        const auto& entry = index.entries()[item];
        _host.run(ADD,
            { { "item", actions::FormRef{ .plugin = index.plugins()[entry.plugin].name, .localId = index.localId(entry) } }, { "count", count } },
            [this, item](const actions::ActionResult& result) {
                _result.set(result);
                _resultItem = item;
            });
    }
}

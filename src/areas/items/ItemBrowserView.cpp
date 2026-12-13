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
    constexpr auto SLOT_KEY = "items.slot";
    constexpr auto EACH_KEY = "items.each";

    /**
     * An option's switch under Options: the option, and its text's key, `.help` after it for its help.
     */
    struct OptionRow
    {
        cheats_tools::areas::items::BrowserOption option;
        const char* key;
    };

    constexpr std::array OPTION_ROWS{ OptionRow{ cheats_tools::areas::items::BrowserOption::ObtainableOnly, "items.option.obtainableOnly" },
        OptionRow{ cheats_tools::areas::items::BrowserOption::CollapseSameNames, "items.option.collapseSameNames" },
        OptionRow{ cheats_tools::areas::items::BrowserOption::PluginsByName, "items.option.pluginsByName" } };

    /**
     * Whether an option is on, as the index lists by it.
     */
    bool optionOn(const cheats_tools::items::ItemIndex::Options& options, const cheats_tools::areas::items::BrowserOption option)
    {
        switch (option) {
        case cheats_tools::areas::items::BrowserOption::ObtainableOnly:
            return options.obtainableOnly;
        case cheats_tools::areas::items::BrowserOption::CollapseSameNames:
            return options.collapseSameNames;
        case cheats_tools::areas::items::BrowserOption::PluginsByName:
            return options.pluginsByName;
        }
        return false;
    }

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
     * A weight as the help line writes it: at most two decimals, none where it is whole ("4", "0.5", "0.25").
     */
    std::string weightText(const float weight)
    {
        auto text = std::format("{:.2f}", weight);
        text.erase(text.find_last_not_of('0') + 1);
        if (text.ends_with('.')) {
            text.pop_back();
        }
        return text;
    }

    /**
     * A physical amount and the typed ones after it, as the help line writes a damage or an armor rating: "33" alone,
     * "18 physical, 10 energy" with types; empty where all are 0. A type the texts do not name shows its id.
     */
    std::string amountsText(const std::uint32_t physical, const std::vector<cheats_tools::items::TypedAmount>& typed)
    {
        if (typed.empty()) {
            return physical > 0 ? std::to_string(physical) : std::string();
        }
        std::string text = physical > 0 ? common::formatText("items.stats.physical", physical) : std::string();
        for (const auto& [type, amount] : typed) {
            const auto key = "damageType." + type;
            const auto part = common::formatText("items.stats.typed", amount, common::Texts::get().has(key) ? common::text(key) : type);
            text = text.empty() ? part : common::formatText("items.stats.list", text, part);
        }
        return text;
    }

    /**
     * What the help line says of an item before its count and plugin: a weapon's damage and ammo, an armor's rating, the
     * weight and value; each a sentence, left out where it has nothing to say.
     */
    std::string statsText(const cheats_tools::items::ItemStats& stats)
    {
        std::vector<std::string> sentences;
        if (stats.damage) {
            if (const auto damage = amountsText(*stats.damage, stats.damages); !damage.empty()) {
                sentences.push_back(common::formatText("items.stats.damage", damage));
            }
        }
        if (!stats.ammo.empty()) {
            sentences.push_back(common::formatText("items.stats.ammo", stats.ammo));
        }
        if (stats.armorRating) {
            if (const auto rating = amountsText(*stats.armorRating, stats.resistances); !rating.empty()) {
                sentences.push_back(common::formatText("items.stats.armor", rating));
            }
        }
        if (stats.weight > 0.0f || stats.value != 0) {
            sentences.push_back(common::formatText("items.stats.weightValue", weightText(stats.weight), stats.value));
        }
        std::string text;
        for (const auto& sentence : sentences) {
            text += (text.empty() ? "" : " ") + sentence;
        }
        return text;
    }

    /**
     * The mods an item comes with, as the help line's last sentence: "Comes with Standard Receiver, Short Barrel.";
     * empty for none.
     */
    std::string modsText(const std::vector<std::string>& mods)
    {
        if (mods.empty()) {
            return {};
        }
        std::string list;
        for (const auto& mod : mods) {
            list += (list.empty() ? "" : ", ") + mod;
        }
        return common::formatText("items.stats.mods", list);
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
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * items in their sections. The row whose exact amount is typed is drawn wherever it is, as its text input needs.
     */
    std::optional<ui::PointedRow> ItemBrowserView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = "ItemRows",
                .index = index,
                .revision = index ? index->revision() : 0,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(0, 0, _browser.query()).size();
                    },
                .lead =
                    [&] {
                        return lead(*index);
                    },
                .pinned = [&]() -> std::optional<ui::ListRow> {
                    if (_typedSection && _typedItem && *_typedSection < _sections.size()) {
                        const auto& items = _sections[*_typedSection].items;
                        if (const auto at = std::ranges::find(items, *_typedItem); at != items.end()) {
                            return ui::ListRow{ *_typedSection, static_cast<std::size_t>(at - items.begin()) };
                        }
                    }
                    return std::nullopt;
                },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawItem(*index, section, _sections[section].items[row]);
                    } });
    }

    /**
     * Keeps the panel's query, so the list shows only the items it finds, and answers how many items of the whole load
     * order match it, which the area list counts. Asking reads the items the first time.
     */
    std::size_t ItemBrowserView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("ItemBrowserView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(0, 0, query).size() : 0;
        });
    }

    /**
     * Opened by a search, the browser shows what it found in every plugin and type, as the area list counted it.
     */
    void ItemBrowserView::shown(const bool searching)
    {
        if (searching) {
            _source = 0;
            _filter = 0;
            _slot = 0;
        }
        _browser.markStale();
    }

    void ItemBrowserView::setSource(const std::size_t source)
    {
        _source = source;
        _browser.markStale();
    }

    void ItemBrowserView::setFilter(const std::size_t filter)
    {
        _filter = filter;
        _browser.markStale();
    }

    void ItemBrowserView::setSlot(const std::size_t slot)
    {
        _slot = slot;
        _browser.markStale();
    }

    /**
     * Whether the Type list's choice is Armor or a group of it, so the Slot list shows.
     */
    bool ItemBrowserView::armorChosen(const ItemIndex& index) const
    {
        return _filter < index.filters().size() && index.filters()[_filter].type == cheats_tools::items::ItemType::Armor;
    }

    /**
     * The chosen slot's bit, as the index finds by it; none for All slots.
     */
    std::optional<std::size_t> ItemBrowserView::slotBit() const
    {
        return _slot == 0 ? std::nullopt : std::optional(_slot - 1);
    }

    /**
     * Takes the list's items again, and the From and Type lists' texts: each source with how many items it has of the
     * type and a plugin's load-order index, in the order the index gives (load order or by name), each type and group
     * with how many the source has of it. Each list shows its first, the chosen one and those with items. A source or a
     * type the index does not have is the first.
     */
    void ItemBrowserView::refresh(const ItemIndex& index)
    {
        if (_source >= index.sources().size()) {
            _source = 0;
        }
        if (_filter >= index.filters().size()) {
            _filter = 0;
        }
        if (!armorChosen(index) || _slot > cheats_tools::items::BIPED_SLOTS) {
            _slot = 0;
        }
        _shown = index.find(_source, _filter, _browser.query(), slotBit());
        buildSections(index);
        // one section has its name over its items, and does not fold
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            sections.push_back({ .id = section.key, .name = section.name, .count = section.count, .rows = section.items.size(), .depth = section.depth });
        }
        _browser.list().setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain);

        _sourceNames.clear();
        _sourceCounts.clear();
        _sourceLeads.clear();
        _sourcePlaces.clear();
        for (const auto place : index.sourcesInOrder()) {
            if (place == 0 || place == _source || index.count(place, _filter) > 0) {
                _sourcePlaces.push_back(place);
            }
        }
        for (std::size_t place = 0; place < index.sources().size(); ++place) {
            const auto& source = index.sources()[place];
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
        listSlots(index);
    }

    /**
     * The Slot list's texts while armor is chosen: All slots with how many the source has of the type, then each biped
     * slot ("47 Eyes") with how many of them are worn in it. It shows All slots, the chosen one and those with items.
     */
    void ItemBrowserView::listSlots(const ItemIndex& index)
    {
        _slotNames.clear();
        _slotCounts.clear();
        _slotPlaces.clear();
        if (!armorChosen(index)) {
            return;
        }
        // no lead, so the chosen slot shows no check, as the Type list's
        const auto counts = index.slotCounts(_source, _filter);
        _slotNames.push_back(common::text("items.slot.all"));
        _slotCounts.push_back(std::to_string(index.count(_source, _filter)));
        _slotPlaces.push_back(0);
        _slotLeads.assign(counts.size() + 1, std::string());
        for (std::size_t bit = 0; bit < counts.size(); ++bit) {
            _slotNames.push_back(common::text("items.slot." + std::to_string(cheats_tools::items::FIRST_BIPED_SLOT + static_cast<int>(bit))));
            _slotCounts.push_back(std::to_string(counts[bit]));
            if (counts[bit] > 0 || bit + 1 == _slot) {
                _slotPlaces.push_back(bit + 1);
            }
        }
    }

    /**
     * What stands above the items: the heading, what the filters choose, "Fallout4.esm · Armor · 47 Eyes"; From and
     * Type, and Slot while armor is chosen, each the options of its places with their counts; Each of the n listed; and
     * the Options' switches, on as the index lists, each set for the session through the host, never saved.
     */
    ui::FilterLead ItemBrowserView::lead(const ItemIndex& index)
    {
        std::string typeName = _filter < _filterNames.size() ? _filterNames[_filter] : std::string();
        typeName.erase(0, typeName.find_first_not_of(' '));
        auto heading = std::format("{} \xC2\xB7 {}", _source < _sourceNames.size() ? _sourceNames[_source] : std::string(), typeName);
        if (_slot != 0 && _slot < _slotNames.size()) {
            heading += std::format(" \xC2\xB7 {}", _slotNames[_slot]);
        }
        ui::FilterLead lead{ .heading = std::move(heading), .listed = _shown.size() };
        const auto fromCount = index.count(_source, 0);
        lead.choices.push_back(ui::placedChoice(FROM_KEY,
            _source,
            { .places = _sourcePlaces, .names = _sourceNames, .counts = _sourceCounts, .leads = _sourceLeads, .ruleAfter = 0 },
            common::pluralText("items.from.help", fromCount, fromCount),
            [this](const std::size_t place) {
                _source = place;
            }));
        const auto typeCount = index.count(_source, _filter);
        lead.choices.push_back(ui::placedChoice(TYPE_KEY,
            _filter,
            { .places = _filterPlaces, .names = _filterNames, .counts = _filterCounts, .leads = _filterLeads },
            common::pluralText("items.type.help", typeCount, typeCount),
            [this](const std::size_t place) {
                _filter = place;
            }));
        if (!_slotPlaces.empty()) {
            const auto slotCount = _slot < _slotCounts.size() ? std::stoull(_slotCounts[_slot]) : 0ull;
            lead.choices.push_back(ui::placedChoice(SLOT_KEY,
                _slot,
                { .places = _slotPlaces, .names = _slotNames, .counts = _slotCounts, .leads = _slotLeads, .ruleAfter = 0 },
                common::pluralText("items.slot.help", slotCount, slotCount),
                [this](const std::size_t place) {
                    _slot = place;
                }));
        }
        lead.ownRow = [this, &index](const ImVec2& pos) {
            return drawEach(index, pos);
        };
        for (const auto& row : OPTION_ROWS) {
            ui::FilterSwitch option{ .key = row.key, .on = optionOn(index.options(), row.option) };
            if (_host.setOption) {
                option.set = [this, which = row.option](const bool on) {
                    _host.setOption(which, on);
                };
            }
            lead.options.push_back(std::move(option));
        }
        return lead;
    }

    /**
     * Each of the n listed: its name counts the items the list shows, and its amount control, a slider over its stops
     * with Add n each in the value's place, adds that amount of every one of them through Add each. Disabled with none
     * listed, or more than Add each takes at once, which the help line says.
     */
    std::optional<ui::PointedRow> ItemBrowserView::drawEach(const ItemIndex& index, const ImVec2& pos)
    {
        const auto listed = _shown.size();
        const bool enabled = listed > 0 && listed <= MAX_ADD_EACH;
        const auto label = common::formatText("items.each.name", listed);
        const auto sourceId = _source == 0 ? std::string("all") : index.plugins()[index.sources()[_source].plugin].name;
        const ui::RowFavorite favorite{ .action = ADD_EACH,
            .params = { { "source", sourceId },
                { "type", index.filterId(_filter) },
                { "query", _browser.query().text() },
                { "slot", _slot == 0 ? 0 : cheats_tools::items::FIRST_BIPED_SLOT + static_cast<int>(_slot) - 1 },
                { actions::COUNT_PARAM, EACH_STOPS[(std::min)(_eachStop, EACH_STOPS.size() - 1)] } } };
        const auto drawn = ui::drawActionRow(pos,
            { .key = EACH_KEY,
                .label = label,
                .stops = EACH_STOPS,
                .buttonText =
                    [](const int amount) {
                        return common::formatText("items.each.button", amount);
                    },
                .enabled = enabled,
                .favorite = &favorite },
            _eachStop,
            _eachResults,
            [&](const ui::ActionRowDrawn&) {
                if (listed == 0) {
                    return common::text("items.each.helpNone");
                }
                if (listed > MAX_ADD_EACH) {
                    return common::formatText("items.each.helpTooMany", listed, MAX_ADD_EACH);
                }
                std::string typeName = _filter < _filterNames.size() ? _filterNames[_filter] : std::string();
                typeName.erase(0, typeName.find_first_not_of(' '));
                typeName = _filter == 0 ? common::text("items.each.items") : lowerFirst(typeName);
                return _source == 0 ? common::formatText("items.each.helpAll", typeName, MAX_ADD_EACH)
                                    : common::formatText("items.each.help", _sourceNames[_source], typeName, MAX_ADD_EACH);
            });
        if (drawn.pressed) {
            auto params = favorite.params;
            params[actions::COUNT_PARAM] = *drawn.pressed;
            _host.run(ADD_EACH, params, _eachResults.keeper(EACH_KEY));
        }
        return drawn.pointed;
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
     * An item's row: its name, and the amount control, a slider over the stops with Add in its value's place. A press on
     * Add adds the amount; a long press on it types an exact amount, which Done adds. The help line has the plugin and
     * how many the player has.
     */
    std::optional<ui::PointedRow> ItemBrowserView::drawItem(const ItemIndex& index, const std::size_t section, const std::size_t item)
    {
        const auto& entry = index.entries()[item];
        const auto key = itemKey(index, entry);
        const auto found = ui::foundIn(_browser.query(), index.name(item));
        auto& amount = _amounts[item];
        const ui::RowFavorite favorite{ .action = ADD,
            .params = { { "item", actions::FormRef{ .plugin = index.plugins()[entry.plugin].name, .localId = index.localId(entry) } },
                { actions::COUNT_PARAM, AMOUNT_STOPS[(std::min)(amount, AMOUNT_STOPS.size() - 1)] } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = index.name(item),
                .stops = AMOUNT_STOPS,
                .buttonText =
                    [](const int amount) {
                        return common::formatText("items.add.button", amount);
                    },
                .exactAmount = true,
                .found = found,
                .favorite = &favorite },
            amount,
            _results,
            [&](const ui::ActionRowDrawn&) {
                const int have = _host.inventoryCount(entry.formId);
                const auto haveText = have > 0 ? common::formatText("items.row.have", have) : common::text("items.row.none");
                const auto stats = _host.stats ? _host.stats(entry.formId) : std::nullopt;
                auto help = stats ? statsText(*stats) : std::string();
                help += (help.empty() ? "" : " ") + common::formatText("items.row.help", haveText, index.plugins()[entry.plugin].name);
                if (index.options().collapseSameNames) {
                    if (const auto same = index.sameNameCount(item, _source, _filter); same > 1) {
                        help += " " + common::pluralText("items.row.sameName", same - 1, same - 1);
                    }
                }
                if (stats) {
                    if (const auto mods = modsText(stats->mods); !mods.empty()) {
                        help += " " + mods;
                    }
                }
                return help;
            });
        if (drawn.typing) {
            _typedSection = section;
            _typedItem = item;
        } else if (_typedItem == item && _typedSection == section) {
            _typedSection.reset();
            _typedItem.reset();
        }
        if (drawn.pressed) {
            add(index, item, *drawn.pressed);
        }
        return drawn.pointed;
    }

    /**
     * Adds an amount of an item through the host's runner, as a press does, and keeps the result with its row.
     */
    void ItemBrowserView::add(const ItemIndex& index, const std::size_t item, const int count)
    {
        const auto& entry = index.entries()[item];
        _host.run(ADD,
            { { "item", actions::FormRef{ .plugin = index.plugins()[entry.plugin].name, .localId = index.localId(entry) } }, { actions::COUNT_PARAM, count } },
            _results.keeper(itemKey(index, entry)));
    }
}

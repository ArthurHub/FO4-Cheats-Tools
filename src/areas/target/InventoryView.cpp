#include "InventoryView.h"

#include <algorithm>
#include <format>

#include <imgui.h>

#include "InventoryActions.h"
#include "core/common/Texts.h"
#include "ui/Drawing.h"
#include "ui/SectionedListPane.h"

using cheats_tools::items::ITEM_TYPES;
using cheats_tools::items::itemTypeId;

namespace
{
    // how often what the pick carries is read again while the page is drawn, in seconds
    constexpr double READ_EVERY = 0.5;
}

namespace cheats_tools::areas::target
{
    /**
     * The list in the height given, in a scrolling pane of its own, or why it has nothing: nothing is picked, the pick
     * carries nothing, or nothing it carries matches the search.
     */
    std::optional<ui::PointedRow> InventoryView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        if (const auto picked = _host.picked(); picked != _picked) {
            _picked = picked;
            _readAt = -1.0;
            _toTop = true;
            _results.clear();
        }
        if (_readAt < 0.0 || ImGui::GetTime() >= _readAt) {
            read();
        }
        if (_list.stale()) {
            refresh();
        }
        auto pointed = ui::drawSectionedList(_list,
            { .id = "InventoryRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(ui::look().controlHeight, height)),
                .headingHelp = "inventory.section",
                .empty = common::text(!_items           ? "inventory.nothingPicked"
                                      : _items->empty() ? "inventory.empty"
                                                        : "inventory.nothingMatches"),
                .drawRow = [&](const std::size_t section, const std::size_t row, float) {
                    return drawItem((*_items)[_sections[section][row]]);
                } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the items it finds, and answers how many of the pick's match it.
     */
    std::size_t InventoryView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        _toTop = true;
        if (query.empty()) {
            return 0;
        }
        read();
        return _items ? static_cast<std::size_t>(std::ranges::count_if(*_items,
                            [&](const CarriedItem& item) {
                                return search::matches(query, search::FoldedName(item.name));
                            }))
                      : 0;
    }

    void InventoryView::shown(bool)
    {
        _readAt = -1.0;
    }

    /**
     * Reads what the pick carries, and has the sections taken again where it changed.
     */
    void InventoryView::read()
    {
        _readAt = ImGui::GetTime() + READ_EVERY;
        auto items = _host.items();
        if (items) {
            search::sortByIdentifier(*items, &CarriedItem::name, [](const CarriedItem& item) {
                return std::pair(item.formId, item.stack);
            });
        }
        if (items != _items) {
            _items = std::move(items);
            _list.markStale();
        }
    }

    /**
     * Takes the sections again: a type of item with any the query finds, in the item browser's order.
     */
    void InventoryView::refresh()
    {
        _sections.clear();
        std::vector<ui::ListSection> sections;
        for (const auto type : ITEM_TYPES) {
            std::vector<std::size_t> places;
            for (std::size_t place = 0; _items && place < _items->size(); ++place) {
                const auto& item = (*_items)[place];
                if (item.type == type && (_list.query().empty() || search::matches(_list.query(), search::FoldedName(item.name)))) {
                    places.push_back(place);
                }
            }
            if (!places.empty()) {
                const std::string id(itemTypeId(type));
                sections.push_back({ .id = id, .name = common::text("items.type." + id), .count = places.size(), .rows = places.size() });
                _sections.push_back(std::move(places));
            }
        }
        _list.setSections(std::move(sections), ui::Headings::Folding, std::exchange(_toTop, false));
    }

    /**
     * A stack's row: its name with its count, whether it is equipped, then Equip, where the pick can, and Remove, off for a
     * quest's item.
     */
    std::optional<ui::PointedRow> InventoryView::drawItem(const CarriedItem& item)
    {
        const auto key = std::format("{:08X}:{}", item.formId, item.stack);
        const auto label = item.count > 1 ? common::formatText("inventory.row", item.name, item.count) : item.name;
        const auto removeText = common::text("inventory.remove");
        const auto equipText = item.equippable ? common::text("inventory.equip") : std::string();
        const auto equipped = item.equipped ? common::text("inventory.equipped") : std::string();
        const auto found = ui::foundIn(_list.query(), item.name);
        std::size_t noStop = 0;
        const auto row = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = label,
                .buttonText =
                    [&](int) {
                        return removeText;
                    },
                .found = found,
                .tag = equipped,
                .secondText = equipText,
                .mainDisabled = item.quest,
                .secondDisabled = item.equipped,
                .wholeRow = false },
            noStop,
            _results,
            [&](const ui::ActionRowDrawn& drawn) {
                auto help = item.plugin.empty() ? common::formatText("inventory.row.help.madeInGame", std::format("{:08X}", item.formId))
                                                : common::formatText("inventory.row.help", std::format("{:08X}", item.formId), item.plugin);
                help += " " + common::text(drawn.onSecond ? "inventory.equip.help" : item.quest ? "inventory.row.quest" : "inventory.remove.help");
                return help;
            });
        if (row.pressed || row.second) {
            _host.run(row.second ? EQUIP_ITEM : REMOVE_ITEM,
                { { ITEM_PARAM, std::format("{:08X}", item.formId) }, { STACK_PARAM, item.stack } },
                [this, keep = _results.keeper(key)](const actions::ActionResult& result) {
                    keep(result);
                    _readAt = -1.0;
                });
        }
        return row.pointed;
    }
}

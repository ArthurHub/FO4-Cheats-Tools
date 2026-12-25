#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "items/ItemIndex.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"

namespace cheats_tools::areas::target
{
    // the parameters a row's actions take a carried stack by: its item's form ID, in hex, as an item may be made in the
    // game, and its place among the item's stacks
    inline constexpr auto ITEM_PARAM = "item";
    inline constexpr auto STACK_PARAM = "stack";

    /**
     * A stack the pick carries, as Target » Inventory lists it.
     */
    struct CarriedItem
    {
        std::uint32_t formId = 0;
        int stack = 0;
        cheats_tools::items::ItemType type = cheats_tools::items::ItemType::Misc;
        std::string name;
        // empty for an item made in the game
        std::string plugin;
        int count = 1;
        bool equipped = false;
        // whether the pick is an actor that can equip it
        bool equippable = false;
        // whether a quest holds it, so it is not removed
        bool quest = false;

        bool operator==(const CarriedItem&) const = default;
    };

    /**
     * What Target » Inventory asks of the game, which a test gives without one.
     */
    struct InventoryHost
    {
        // the pick's form ID, 0 for none
        std::function<std::uint32_t()> picked;
        // what it carries now; none while nothing is picked
        std::function<std::optional<std::vector<CarriedItem>>()> items;
        ui::RowRunner run;
    };

    /**
     * Target » Inventory, as the design system's InventoryPage: what the pick carries, a section a type of item, each row a
     * stack with Remove, and Equip before it for what an actor can hold or wear. Read again twice a second while it is
     * drawn, and after a row ran. The panel's search narrows it by name.
     */
    class InventoryView : public ui::PageView
    {
    public:
        explicit InventoryView(InventoryHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

    private:
        void read();
        void refresh();
        std::optional<ui::PointedRow> drawItem(const CarriedItem& item);

        InventoryHost _host;
        // what the pick carried as last read, none while nothing is picked, and when it is read again, on ImGui's clock
        std::optional<std::vector<CarriedItem>> _items;
        double _readAt = -1.0;
        std::uint32_t _picked = 0;
        // the items of each section, as places in _items
        std::vector<std::vector<std::size_t>> _sections;
        // whether the sections are taken for another pick or query, so the list starts at its top
        bool _toTop = true;
        ui::SectionedList _list;
        ui::RowResults _results;
    };
}

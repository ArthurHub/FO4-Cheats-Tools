#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "ModStack.h"
#include "StackChoice.h"
#include "actions/Action.h"
#include "items/ModIndex.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::items
{
    /**
     * What Items » Mods asks of the game, which a test gives without one.
     */
    struct ModsHost
    {
        // the load order's object mods, read on the first call; null before the game's data is loaded
        std::function<const cheats_tools::items::ModIndex*()> index;
        // the player's weapon and armor stacks, and their names, as the choice of the item has them
        std::function<std::vector<ModStack>()> stacks;
        // a form by its form ID as an action names it, its plugin and its form ID within it; none where it has no plugin
        std::function<std::optional<actions::FormRef>(std::uint32_t formId)> formRef;
        // an item's name as the panel shows it, without its sorting tag while [Items] hides them
        std::function<std::string(const std::string& name)> itemName;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Items » Mods, as the design system's ModsPage: Item and Equip the item pinned under a folding heading that names
     * the item, above the mods and legendary effects of the load order that fit it, in sections by slot, Legendary first.
     * Item lists the held weapon and the worn pieces, a rule, then the other stacks carried, each one a mod fits; picking one
     * only chooses what the page shows. Each mod is an action row with Attach, Add loose before it where it has a loose
     * item, and the star; the attached one is tagged with its Attach disabled, and the attached legendary effect has
     * Remove. The page reads the stacks again while it is shown, so it follows the inventory.
     */
    class ModsView : public ui::PageView
    {
    public:
        explicit ModsView(ModsHost host)
            : _host(std::move(host)),
              _choice({ .stacks = _host.stacks, .itemName = _host.itemName })
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        void forget();
        void pick(std::size_t option);

        // the item the page shows, null for none
        [[nodiscard]] const ModStack* item() const
        {
            return _choice.item();
        }

        // the Item list's names and details, in its order, as it last took them
        [[nodiscard]] const std::vector<std::string>& itemNames() const
        {
            return _choice.names();
        }

        [[nodiscard]] const std::vector<std::string>& itemDetails() const
        {
            return _choice.details();
        }

        // the sections' names, in the list's order, as it last took them
        [[nodiscard]] std::vector<std::string> sectionNames() const;

    private:
        void readStacks();
        void ranOut(const actions::ActionResult& result);
        void refresh(const cheats_tools::items::ModIndex& index);
        [[nodiscard]] std::optional<actions::FormRef> itemRef(const ModStack& stack) const;
        std::optional<ui::PointedRow> drawItemHeading(const ImVec2& pos, float width);
        std::optional<ui::PointedRow> drawItemChoice(const ImVec2& pos);
        std::optional<ui::PointedRow> drawEquip(const ImVec2& pos);
        [[nodiscard]] std::string equipHelp(const ModStack& stack) const;
        std::optional<ui::PointedRow> drawMod(const cheats_tools::items::ModIndex& index, const cheats_tools::items::ModSlot& slot, std::size_t place);
        [[nodiscard]] std::string modHelp(const cheats_tools::items::ModIndex& index, const cheats_tools::items::ModSlot& slot, std::size_t place) const;

        ModsHost _host;

        // the item shown, chosen among the stacks a mod fits; not read again while a run of the page's waits for the game
        StackChoice _choice;
        bool _running = false;

        // the item the list's sections were last taken for, and whether they start at the list's top when next taken
        std::optional<std::pair<std::uint32_t, std::uint32_t>> _sectionsFor;
        bool _toTop = true;

        // what fits the item shown, and its mods the query finds, taken again as the stacks, the item or the query change
        cheats_tools::items::ModFit _fullFit;
        cheats_tools::items::ModFit _fit;
        const cheats_tools::items::ModIndex* _shownIndex = nullptr;

        // the list's query, sections and folds, kept for the session, and whether Item and Equip are folded
        ui::SectionedList _list;
        bool _itemFolded = false;

        // the last result of a mod's row, by the mod's place, and of Equip, each marked on its row until read
        ui::RowResults _results;
        ui::RowResults _equipResults;
    };
}

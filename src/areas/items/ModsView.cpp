#include "ModsView.h"

#include <algorithm>
#include <format>
#include <utility>

#include <imgui_internal.h>

#include "ItemActions.h"
#include "ModActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Choices.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/perf/Perf.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::items::ItemType;
using cheats_tools::items::ModFit;
using cheats_tools::items::ModIndex;
using cheats_tools::items::ModSlot;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the keys of the pinned rows: their texts, and their targets
    constexpr auto ITEM_KEY = "items.mods.item";
    constexpr auto EQUIP_KEY = "items.mods.equip";
    constexpr auto HEADING_KEY = "items.mods.heading";

    // " · ", between an item's name and where it is
    constexpr auto DOT = " \xC2\xB7 ";

    /**
     * A mod's target key: its plugin and its form ID within it, as Attach takes it.
     */
    std::string modKey(const ModIndex& index, const std::size_t place)
    {
        const auto& entry = index.entries()[place];
        return std::format("{}:0x{:X}", index.plugins()[entry.plugin].name, index.localId(entry));
    }

    /**
     * Whether two armor pieces share a biped slot, so wearing one takes the other off.
     */
    bool shareSlot(const std::vector<int>& a, const std::vector<int>& b)
    {
        return std::ranges::any_of(a, [&b](const int slot) {
            return std::ranges::find(b, slot) != b.end();
        });
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The whole page in one scrolling pane, as the other pages that list the load order's things: the item's folding
     * heading and, while it is open, Item and Equip the item, at the top as the list's lead; then the mods that fit the
     * item in sections by slot. Before the game's data is loaded it says the mods are read then. The stacks are read
     * again every STACKS_SECONDS, and the list taken again where they changed, keeping its place for the same item.
     */
    std::optional<ui::PointedRow> ModsView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto index = _host.index();
        if (!index) {
            ui::drawMutedText(common::text("items.mods.notReadYet"), width);
            return std::nullopt;
        }
        readStacks();
        if (_list.stale() || _shownIndex != index) {
            refresh(*index);
        }

        const float rowStep = look().controlHeight + look().space2;
        const auto* shown = item();
        std::string empty;
        if (!shown) {
            empty = common::text("items.mods.noItem");
        } else if (_fullFit.slots.empty() || (_fullFit.count() == 0 && _list.query().empty())) {
            empty = common::formatText("items.mods.nothingFits", _choice.shownName(*shown));
        } else {
            empty = common::formatText("items.mods.nothingMatches", _choice.shownName(*shown));
        }
        // the pane reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other pages'
        auto pointed = ui::drawSectionedList(_list,
            { .id = "ModRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "items.mods.section",
                .empty = std::move(empty),
                .leadHeight = look().controlHeight + (_itemFolded ? 0.0f : rowStep * 2.0f),
                .lead =
                    [&](const float left, const float top) {
                        auto leadPointed = drawItemHeading(ImGui::GetCursorScreenPos(), controls::rowWidth());
                        if (!_itemFolded) {
                            ImGui::SetCursorPos(ImVec2(left, top + look().controlHeight + rowStep));
                            if (auto equip = drawEquip(ImGui::GetCursorScreenPos())) {
                                leadPointed = std::move(equip);
                            }
                            ImGui::SetCursorPos(ImVec2(left, top + look().controlHeight));
                            if (auto choice = drawItemChoice(ImGui::GetCursorScreenPos())) {
                                leadPointed = std::move(choice);
                            }
                        }
                        return leadPointed;
                    },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        const auto& slot = _fit.slots[section];
                        return drawMod(*index, slot, slot.mods[row]);
                    } });
        if (_list.stale()) {
            refresh(*index);
        }

        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the mods it finds, and answers how many mods that fit the item
     * shown match it, which the area list counts. It does not change the item.
     */
    std::size_t ModsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("ModsView::search");
        _list.setQuery(query);
        _toTop = true;
        if (query.empty()) {
            return 0;
        }
        const auto index = _host.index();
        if (!index) {
            return 0;
        }
        readStacks();
        if (_shownIndex != index) {
            refresh(*index);
        }
        return index->find(_fullFit, query).count();
    }

    /**
     * The page is shown: the stacks are read again on its first frame.
     */
    void ModsView::shown([[maybe_unused]] const bool searching)
    {
        _choice.readAgain();
        _list.markStale();
    }

    /**
     * Forgets the item picked, the folds and the results, as a session load does: the inventory is another's.
     */
    void ModsView::forget()
    {
        _choice.forget();
        _sectionsFor.reset();
        _toTop = true;
        _list.clear();
        _itemFolded = false;
        _running = false;
        _results.clear();
        _equipResults.clear();
    }

    /**
     * A run of the page's gave a result: once it is final, the stacks are read again on the next frame.
     */
    void ModsView::ranOut(const actions::ActionResult& result)
    {
        if (result.status != actions::ResultStatus::Pending) {
            _running = false;
            _choice.readAgain();
        }
    }

    /**
     * Picks the item at a place of the Item list, as a press on it does, and keeps it for the session.
     */
    void ModsView::pick(const std::size_t option)
    {
        _choice.pick(option);
        _list.markStale();
    }

    std::vector<std::string> ModsView::sectionNames() const
    {
        std::vector<std::string> names;
        for (const auto& section : _list.sections()) {
            names.push_back(section.name);
        }
        return names;
    }

    /**
     * Reads the stacks again where it is time, and marks the list stale where they changed. Not while a run of the page's
     * waits for the game: an attach to an equipped item unequips and equips it again on the way, which would show another
     * item for a moment.
     */
    void ModsView::readStacks()
    {
        if (!_running && _choice.read(ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0)) {
            _list.markStale();
        }
    }

    /**
     * Takes the Item list, the item shown and what fits it again, and the list's sections: Legendary first, then each
     * slot that lists a mod, each with how many mods it lists that the query finds, a search leaving out those it finds
     * none in. Sections fold where there are more than one.
     */
    void ModsView::refresh(const ModIndex& index)
    {
        _shownIndex = &index;
        _choice.take([&index](const ModStack& stack) {
            return index.fit(stack.target).count() > 0;
        });
        const auto* shown = item();
        _fullFit = shown ? index.fit(shown->target) : ModFit();
        _fit = index.find(_fullFit, _list.query());
        // a search shows only the slots it finds mods in
        if (!_list.query().empty()) {
            std::erase_if(_fit.slots, [](const ModSlot& slot) {
                return slot.mods.empty();
            });
        }
        std::vector<ui::ListSection> sections;
        for (const auto& slot : _fit.slots) {
            const auto id = std::format("{:08X}", slot.attachPoint);
            const auto name = slot.legendary ? common::text("items.mods.legendary") : slot.name;
            sections.push_back({ .id = id, .name = name, .count = slot.mods.size(), .rows = slot.mods.size() });
        }
        const auto headings = sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain;
        // the list keeps its place while the same item changes, as an attach renames it, and starts at its top for
        // another item or another search
        const auto shownKey = _choice.key();
        const bool toTop = std::exchange(_toTop, false) || shownKey != _sectionsFor;
        _sectionsFor = shownKey;
        _list.setSections(std::move(sections), headings, toTop);
    }

    /**
     * A stack's item as an action names it, its plugin and form ID within it; none for one with no plugin.
     */
    std::optional<actions::FormRef> ModsView::itemRef(const ModStack& stack) const
    {
        if (stack.plugin.empty()) {
            return std::nullopt;
        }
        return actions::FormRef{ .plugin = stack.plugin, .localId = stack.localId };
    }

    /**
     * The item's folding heading, at the top: the item shown and where it is, "Combat Rifle · held", and how many mods
     * fit it; "No item" for none. A press folds Item and Equip the item away, so more of the list fits, or opens them.
     */
    std::optional<ui::PointedRow> ModsView::drawItemHeading(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto text = _choice.heading(common::text("items.mods.heading.none"));
        const auto row = controls::addFoldingRow("##item", _itemFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = std::to_string(_fit.count()), .color = colors().muted } };
            controls::drawFoldingHeading(text, pos, width, _itemFolded, counts);
            controls::targets().add(controls::target::ROW, HEADING_KEY, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = text, .help = common::text(_itemFolded ? "items.mods.heading.helpFolded" : "items.mods.heading.help") };
        }
        return pointed;
    }

    /**
     * Item: the framework's dropdown of the Item list, each option's detail where it is, a rule after the held and worn
     * ones, its slot kept so it lines up with the rows under it. Disabled on None while there is no item. Picking one
     * shows its mods and keeps it for the session; it never equips. The help line tells the option the ray is on.
     */
    std::optional<ui::PointedRow> ModsView::drawItemChoice(const ImVec2& pos)
    {
        std::vector<std::string_view> texts(_choice.names().begin(), _choice.names().end());
        std::vector<std::string_view> details(_choice.details().begin(), _choice.details().end());
        const auto none = common::text("items.mods.item.none");
        const bool disabled = texts.empty();
        if (disabled) {
            texts.emplace_back(none);
            details.emplace_back();
        }
        auto chosen = _choice.chosen();
        const auto label = common::text(ITEM_KEY);
        std::optional<std::size_t> pointedOption;
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledDropdown(label,
                chosen,
                texts,
                { .disabled = disabled, .slot = ui::slotWidth(), .key = ITEM_KEY },
                { .details = details, .ruleAfter = _choice.ruleAfter() },
                &pointedOption) &&
            !disabled) {
            pick(chosen);
        }
        if (pointedOption && *pointedOption < texts.size()) {
            return ui::PointedRow{ .text = label, .help = std::string(texts[*pointedOption]) };
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            return ui::PointedRow{ .text = label, .help = common::text(disabled ? "items.mods.item.helpNone" : "items.mods.item.help") };
        }
        return std::nullopt;
    }

    /**
     * Equip the item: a plain Equip that equips the item shown in place of what is held or worn in its slots. Disabled
     * while it is held or worn, for a power armor piece, which goes on a frame, and while there is none; the help line
     * says why, or what it replaces. No star: it acts on the item picked, which a favorite does not keep.
     */
    std::optional<ui::PointedRow> ModsView::drawEquip(const ImVec2& pos)
    {
        const auto* shown = item();
        const bool enabled = shown && !shown->equipped && !shown->powerArmor && itemRef(*shown);
        const auto label = common::text(EQUIP_KEY);
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(pos,
            { .key = EQUIP_KEY,
                .label = label,
                .buttonText =
                    [](int) {
                        return common::text("items.mods.equip.button");
                    },
                .enabled = enabled,
                .wholeRow = false },
            stop,
            _equipResults,
            [&](const ui::ActionRowDrawn&) {
                return shown ? equipHelp(*shown) : common::text("items.mods.equip.none");
            });
        if (drawn.pressed && enabled) {
            _running = true;
            _host.run(EQUIP, { { "item", *itemRef(*shown) }, { "stack", static_cast<int>(shown->stack) } }, [this](const actions::ActionResult& result) {
                _equipResults.set(EQUIP_KEY, result);
                ranOut(result);
            });
        }
        return drawn.pointed;
    }

    /**
     * What Equip the item says of an item: why it cannot equip it, or what it equips it in place of, the held weapon for
     * a weapon, the pieces worn in its slots for an armor.
     */
    std::string ModsView::equipHelp(const ModStack& stack) const
    {
        const auto name = _choice.shownName(stack);
        if (stack.held()) {
            return common::formatText("items.mods.equip.held", name);
        }
        if (stack.worn()) {
            return common::formatText("items.mods.equip.worn", name);
        }
        if (stack.powerArmor) {
            return common::formatText("items.mods.equip.powerArmor", name);
        }
        if (stack.target.kind == ItemType::Weapon) {
            const auto held = std::ranges::find_if(_choice.stacks(), &ModStack::held);
            return held != _choice.stacks().end() ? common::formatText("items.mods.equip.replacesHeld", name, _choice.shownName(*held))
                                                  : common::formatText("items.mods.equip.toHand", name);
        }
        std::string replaced;
        for (const auto& other : _choice.stacks()) {
            if (other.worn() && shareSlot(other.bipedSlots, stack.bipedSlots)) {
                replaced += (replaced.empty() ? "" : ", ") + _choice.shownName(other);
            }
        }
        return replaced.empty() ? common::formatText("items.mods.equip.wear", name) : common::formatText("items.mods.equip.replacesWorn", name, replaced);
    }

    /**
     * A mod's row: its name, the Attached tag on the one attached now, whose Attach is disabled, Attach, and before it
     * Remove on the attached legendary effect, else Add loose where the mod has a loose item; pressed on its buttons
     * only. The star keeps Attach with the mod alone, named for the item ("Long Barrel · Combat Rifle"), which a
     * favorite runs on the held weapon or a worn piece. Each runs on the item shown, by its place in its chain.
     */
    std::optional<ui::PointedRow> ModsView::drawMod(const ModIndex& index, const ModSlot& slot, const std::size_t place)
    {
        const auto* shown = item();
        const auto& entry = index.entries()[place];
        const auto key = modKey(index, place);
        const bool attached = slot.attached == place;
        const auto looseRef = entry.looseItem != 0 && _host.formRef ? _host.formRef(entry.looseItem) : std::nullopt;
        const bool removable = attached && slot.legendary;
        const auto secondText = removable ? common::text("items.mods.remove") : looseRef ? common::text("items.mods.addLoose") : std::string();
        const auto tag = attached ? common::text("items.mods.tag.attached") : std::string();
        const auto found = ui::foundIn(_list.query(), entry.name);
        const actions::FormRef modRef{ .plugin = index.plugins()[entry.plugin].name, .localId = index.localId(entry) };
        const ui::RowFavorite favorite{ .action = ATTACH_MOD, .params = { { "mod", modRef } }, .name = shown ? entry.name + DOT + _choice.recordName(*shown) : entry.name };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = entry.name,
                .buttonText =
                    [](int) {
                        return common::text("action.items.attachMod.button");
                    },
                .enabled = shown != nullptr,
                .found = found,
                .tag = tag,
                .secondText = secondText,
                .mainDisabled = attached,
                .wholeRow = false,
                .favorite = &favorite },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return modHelp(index, slot, place);
            });
        const auto onResult = [this, key](const actions::ActionResult& result) {
            _results.set(key, result);
            ranOut(result);
        };
        // the stacks are held as they are until the run's result, which the handler may give at once
        const auto run = [&](const char* actionId, const actions::ParamValues& params) {
            _running = true;
            _host.run(actionId, params, onResult);
        };
        const auto ref = shown ? itemRef(*shown) : std::nullopt;
        if (drawn.pressed && ref && !attached) {
            run(ATTACH_MOD, { { "mod", modRef }, { "item", *ref }, { "stack", static_cast<int>(shown->stack) } });
        }
        if (drawn.second && ref && removable) {
            run(REMOVE_LEGENDARY, { { "item", *ref }, { "stack", static_cast<int>(shown->stack) } });
        } else if (drawn.second && looseRef) {
            run(ADD, { { "item", *looseRef }, { actions::COUNT_PARAM, 1 } });
        }
        return drawn.pointed;
    }

    /**
     * What a mod's row says: its plugin and slot and the mod it replaces, or on the attached one that another of its
     * slot replaces it; a legendary effect that Attach renames the item and the attached one's Remove leaves it with
     * none; Add loose where it has a loose item; and that it stays in the save.
     */
    std::string ModsView::modHelp(const ModIndex& index, const ModSlot& slot, const std::size_t place) const
    {
        const auto& entry = index.entries()[place];
        const auto& plugin = index.plugins()[entry.plugin].name;
        const bool attached = slot.attached == place;
        std::vector<std::string> parts;
        if (slot.legendary) {
            parts.push_back(attached ? common::text("items.mods.row.legendaryAttached") : common::formatText("items.mods.row.legendaryFrom", plugin));
        } else {
            parts.push_back(attached ? common::formatText("items.mods.row.attached", slot.name) : common::formatText("items.mods.row.from", plugin, slot.name));
        }
        if (!attached && slot.attached) {
            const auto& replaced = index.entries()[*slot.attached].name;
            if (!replaced.empty()) {
                parts.push_back(common::formatText("items.mods.row.replaces", replaced));
            }
        }
        if (!slot.legendary && entry.looseItem != 0) {
            parts.push_back(common::text("items.mods.row.loose"));
        }
        parts.push_back(common::text("items.mods.row.stays"));
        std::string help;
        for (const auto& part : parts) {
            help += (help.empty() ? "" : " ") + part;
        }
        return help;
    }
}

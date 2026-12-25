#include "ItemStatsView.h"

#include <algorithm>
#include <format>

#include <imgui.h>

#include "StatEdits.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/perf/Perf.h"

using cheats_tools::items::ItemSheet;
using cheats_tools::items::StatKind;
using cheats_tools::items::StatRow;
using cheats_tools::items::TYPE_STAT;

namespace
{
    constexpr auto ITEM_KEY = "statsPage.item";
    constexpr std::string_view AMMO = "ammo";
    constexpr std::string_view PROJECTILE = "projectile";
    constexpr std::string_view MODS = "mods";

    const std::string& textOf(const ItemSheet& sheet, const std::string_view key)
    {
        return key == AMMO ? sheet.ammo : key == PROJECTILE ? sheet.projectile : sheet.mods;
    }

    bool sameStats(const ItemSheet& a, const ItemSheet& b)
    {
        return std::ranges::equal(a.stats, b.stats, {}, &StatRow::id, &StatRow::id) && a.ammo == b.ammo && a.projectile == b.projectile && a.mods == b.mods;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): Item at the top as the list's lead, then the stats. The
     * row whose value is typed is drawn wherever it is, as its text input needs.
     */
    std::optional<ui::PointedRow> ItemStatsView::draw(const float width, const float height)
    {
        F4CF_PERF_SCOPE("ItemStatsView::draw");
        readSheet();
        return _browser.draw(width,
            height,
            { .id = "StatRows",
                .index = this,
                .refresh =
                    [this] {
                        refresh();
                    },
                .lead =
                    [this] {
                        return lead();
                    },
                .pinned =
                    [this] {
                        return _typed.pinned();
                    },
                .drawRow =
                    [this](const std::size_t section, const std::size_t row, float) {
                        return drawRow(_sections[section].rows[row], { section, row });
                    } });
    }

    /**
     * Keeps the panel's query, so the page shows only the stats it finds, and answers how many of the item shown match
     * it, which the area list counts.
     */
    std::size_t ItemStatsView::search(const search::SearchQuery& query)
    {
        _toTop = true;
        return _browser.search(query, [&] {
            readSheet();
            std::size_t count = 0;
            for (const auto& section : rowsOf(_sheet, query)) {
                count += section.rows.size();
            }
            return count;
        });
    }

    /**
     * The page is shown: the stacks are read again on its first frame.
     */
    void ItemStatsView::shown([[maybe_unused]] const bool searching)
    {
        _choice.readAgain();
        _browser.markStale();
    }

    /**
     * Forgets the item picked and the results, as a session load does: the inventory is another's.
     */
    void ItemStatsView::forget()
    {
        _choice.forget();
        _sheet = {};
        _sectionsFor.reset();
        _toTop = true;
        _results.clear();
        _browser.markStale();
    }

    void ItemStatsView::pick(const std::size_t option)
    {
        _choice.pick(option);
        _browser.markStale();
    }

    /**
     * Reads the stats of the item shown, and the player's stacks where it is time. The rows are taken again where the
     * item has others, as another item, or a mod attached to it, brings.
     */
    void ItemStatsView::readSheet()
    {
        const bool changed = _choice.read(ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0);
        if (changed || _browser.list().stale()) {
            _choice.take([](const ModStack&) {
                return true;
            });
            _browser.markStale();
        }
        const auto* shown = _choice.item();
        auto sheet = (shown ? _host.sheet(shown->formId, static_cast<int>(shown->stack)) : std::nullopt).value_or(ItemSheet{});
        if (!sameStats(sheet, _sheet)) {
            _browser.markStale();
        }
        _sheet = std::move(sheet);
    }

    /**
     * The rows of a sheet a query finds by their names, in their sections: the stats in the sheet's order, a weapon's
     * ammo and what it fires after its attack, the mods last.
     */
    std::vector<ItemStatsView::Section> ItemStatsView::rowsOf(const ItemSheet& sheet, const search::SearchQuery& query) const
    {
        std::vector<Section> sections;
        const auto add = [&](const std::string_view section, Row row) {
            if (!query.empty() && !search::matches(query, search::FoldedName(row.name))) {
                return;
            }
            auto found = std::ranges::find(sections, section, &Section::id);
            if (found == sections.end()) {
                found = sections.insert(sections.end(), Section{ .id = std::string(section) });
            }
            found->rows.push_back(std::move(row));
        };
        const auto addText = [&](const std::string_view section, const std::string_view key) {
            if (!textOf(sheet, key).empty()) {
                add(section, { .key = std::string(key), .name = common::text("stat." + std::string(key)) });
            }
        };
        for (std::size_t place = 0; place < sheet.stats.size(); ++place) {
            const auto& stat = sheet.stats[place];
            add(stat.section, { .key = stat.id, .name = stat.name.empty() ? common::text("stat." + stat.id) : stat.name, .stat = place });
            // the attack's last stat
            if (stat.section == "attack" && (place + 1 == sheet.stats.size() || sheet.stats[place + 1].section != "attack")) {
                addText("attack", AMMO);
                addText("attack", PROJECTILE);
            }
        }
        addText("item", MODS);
        return sections;
    }

    /**
     * Takes the page's rows again for the item shown and the query. The list keeps its place for the same item.
     */
    void ItemStatsView::refresh()
    {
        _sections = rowsOf(_sheet, _browser.query());
        _listed = 0;
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            _listed += section.rows.size();
            sections.push_back({ .id = section.id, .name = common::text("statsPage.section." + section.id), .count = section.rows.size(), .rows = section.rows.size() });
        }
        const bool toTop = std::exchange(_toTop, false) || _choice.key() != _sectionsFor;
        _sectionsFor = _choice.key();
        _browser.list().setSections(std::move(sections), ui::Headings::Folding, toTop);
    }

    /**
     * What stands above the stats: the heading, the item and where it is, and Item, its dropdown.
     */
    ui::FilterLead ItemStatsView::lead()
    {
        ui::FilterLead lead{ .heading = _choice.heading(common::text("items.mods.heading.none")), .listed = _listed };
        if (_choice.item()) {
            lead.choices.push_back({ .key = ITEM_KEY,
                .names = { _choice.names().begin(), _choice.names().end() },
                .chosen = _choice.chosen(),
                .counts = { _choice.details().begin(), _choice.details().end() },
                .ruleAfter = _choice.ruleAfter(),
                .help = common::text("statsPage.item.help"),
                .pick = [this](const std::size_t option) {
                    pick(option);
                } });
        }
        return lead;
    }

    std::optional<ui::PointedRow> ItemStatsView::drawRow(const Row& row, const ui::ListRow place)
    {
        return row.stat ? drawStat(row, place) : drawText(row);
    }

    /**
     * A text of the item, read only: its ammo, what it fires, or its mods, which its help line has whole.
     */
    std::optional<ui::PointedRow> ItemStatsView::drawText(const Row& row)
    {
        const auto& text = textOf(_sheet, row.key);
        const auto found = ui::foundIn(_browser.query(), row.name);
        if (!ui::drawEditRow({ .key = row.key, .name = row.name, .found = found, .value = text, .readOnly = true }).hovered) {
            return std::nullopt;
        }
        return ui::PointedRow{ .text = row.name, .help = common::formatText("stat." + row.key + ".help", text) };
    }

    /**
     * A stat's row: its value now, changed on the item shown, and Reset while it is changed.
     */
    std::optional<ui::PointedRow> ItemStatsView::drawStat(const Row& row, const ui::ListRow place)
    {
        const auto& stat = _sheet.stats[*row.stat];
        const auto start = stat.start ? cheats_tools::settings::valueText(*stat.start) : std::string();
        const auto tag = stat.start ? common::formatText("statsPage.was", start) : std::string();
        const auto found = ui::foundIn(_browser.query(), row.name);
        const auto drawn = _typed.draw({ .key = row.key,
                                           .name = row.name,
                                           .found = found,
                                           .mark = _results.mark(row.key),
                                           .value = stat.value,
                                           .start = stat.start,
                                           .readOnly = stat.readOnly,
                                           .amber = true,
                                           .tag = tag },
            place);
        if (const auto* shown = _choice.item(); shown && (drawn.set || drawn.reset)) {
            actions::ParamValues params{ { "stat", stat.id },
                { "item", actions::FormRef{ .plugin = shown->plugin, .localId = shown->localId } },
                { "stack", static_cast<int>(shown->stack) } };
            if (drawn.set) {
                params.emplace(actions::VALUE_PARAM, cheats_tools::settings::valueText(*drawn.set));
            }
            _host.run(drawn.set ? SET_STAT : RESET_STAT, params, ui::keepRefusal(_results, row.key));
        }
        _results.follow(row.key, drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        if (drawn.onReset) {
            return ui::PointedRow{ .text = common::text("values.reset"), .help = common::formatText("values.reset.help", row.name, start) };
        }
        ui::PointedRow pointed{ .text = row.name, .help = statHelp(stat) };
        _results.tell(row.key, pointed);
        return pointed;
    }

    /**
     * What a stat's row says: what the stat does, with a gun's shots a second at its speed; that it can only be changed
     * in hand; that the item's record has it, so every copy changes; and its value from before.
     */
    std::string ItemStatsView::statHelp(const StatRow& stat) const
    {
        const bool typed = stat.id.starts_with(TYPE_STAT);
        auto help = common::text(!typed ? "stat." + stat.id + ".help" : _sheet.kind == StatKind::Armor ? "stat.typedResistance.help" : "stat.typedDamage.help");
        if (stat.id == "speed" && _sheet.kind == StatKind::Gun) {
            help += " " + common::formatText("statsPage.shotsPerSecond", std::format("{:.1f}", _sheet.shotsPerSecond));
        }
        if (stat.readOnly) {
            help += " " + common::text("statsPage.onlyInHand");
        }
        if (!_sheet.ownData) {
            help += " " + common::text("statsPage.everyCopy");
        }
        if (stat.start) {
            help += " " + common::formatText("values.was", cheats_tools::settings::valueText(*stat.start));
        }
        return help;
    }
}

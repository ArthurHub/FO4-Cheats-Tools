#include "ListPageView.h"

#include <algorithm>
#include <array>
#include <format>
#include <span>
#include <string>
#include <vector>

#include <imgui_internal.h>

#include "ListActions.h"
#include "areas/pointing/PlaceWhere.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Theme.h"

using cheats_tools::lists::LeveledEntry;
using cheats_tools::lists::LeveledFacts;
using cheats_tools::lists::ListKind;

namespace
{
    namespace controls = f4cf::imgui::controls;

    // the target of the Roll or Spawn row
    constexpr auto GIVE_KEY = "list:give";

    /**
     * Parts as one text, the design's middle dot between them, the empty ones left out.
     */
    std::string dotted(const std::initializer_list<std::string> parts)
    {
        std::string text;
        for (const auto& part : parts) {
            if (!part.empty()) {
                text += (text.empty() ? "" : " \xC2\xB7 ") + part;
            }
        }
        return text;
    }

    /**
     * An entry's own chance of nothing ("25% nothing"), empty for none.
     */
    std::string chanceText(const LeveledEntry& entry)
    {
        return entry.chanceNone > 0 ? common::formatText("listPage.entry.chance", entry.chanceNone) : std::string();
    }

    /**
     * How a list picks among its entries, by its flags.
     */
    std::string picksText(const LeveledFacts& facts)
    {
        return common::text(facts.useAll ? "listPage.picks.every" : facts.allLevels ? "listPage.picks.anyLevel" : "listPage.picks.highest");
    }

    /**
     * What the help line tells of an entry: from which level it can come, how many, and who put it there.
     */
    std::string entryHelp(const LeveledEntry& entry)
    {
        auto help = common::formatText("listPage.entry.help", entry.level, entry.count, std::format("{:08X}", entry.formId));
        if (entry.chanceNone > 0) {
            help += " " + common::formatText("listPage.entry.chance.help", entry.chanceNone);
        }
        if (entry.byScript) {
            help += " " + common::text("listPage.entry.byScript.help");
        }
        return help;
    }
}

namespace cheats_tools::areas::developer::lists
{
    /**
     * The whole page, the list read again every LIST_FACTS_SECONDS. One the game does not have says so.
     */
    std::optional<ui::PointedRow> ListPageView::draw(const float width, float)
    {
        if (_readAt < 0.0 || ImGui::GetTime() - _readAt >= LIST_FACTS_SECONDS) {
            _facts = _host.facts(_formId);
            _readAt = ImGui::GetTime();
        }
        if (!_facts) {
            ui::drawMutedText(common::text("listPage.gone"), width);
            return std::nullopt;
        }
        std::optional<ui::PointedRow> pointed;
        const auto keep = [&pointed](std::optional<ui::PointedRow> row) {
            if (row) {
                pointed = std::move(row);
            }
        };
        keep(drawTable(width));
        keep(drawGive());
        if (_facts->entries.empty()) {
            ui::drawMutedText(common::text("listPage.empty"), width);
            return pointed;
        }
        keep(drawLists(width));
        keep(drawThings(width));
        return pointed;
    }

    /**
     * The list, read-only, as the design's table of lines: how it picks, its chance of nothing with the global that
     * sets it, its plugin and form ID. Its editor ID is the page's name.
     */
    std::optional<ui::PointedRow> ListPageView::drawTable(const float width) const
    {
        controls::sectionHeading(common::text("listPage.list"), ImGui::GetCursorScreenPos().x + width);

        struct Line
        {
            const char* key;
            std::string value;
            std::string note;
        };

        const std::array lines{ Line{ "listPage.picks", picksText(*_facts), _facts->eachInCount ? common::text("listPage.picks.each") : std::string() },
            Line{ "listPage.chanceNone",
                std::format("{}%", _facts->chanceNone),
                _facts->chanceGlobal.empty() ? std::string() : common::formatText("listPage.chanceNone.global", _facts->chanceGlobal) },
            Line{ "listPage.plugin", _facts->plugin, {} },
            Line{ "listPage.formId", std::format("{:08X}", _facts->formId), {} } };
        std::optional<ui::PointedRow> pointed;
        // the lines make a table, with nothing between them
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        for (const auto& [key, value, note] : lines) {
            const auto label = common::text(key);
            if (ui::drawPropLine(label, value, width, note)) {
                pointed = ui::PointedRow{ .text = label, .help = common::text(std::string(key) + ".help") };
            }
        }
        ImGui::Dummy(ImVec2(width, ui::look().space2));
        ImGui::PopStyleVar();
        return pointed;
    }

    /**
     * Roll, or Spawn for a list of NPCs, in the amount chosen, with the star that keeps it, and Where under Spawn. The view is held by its run,
     * whose result may come once the page is closed.
     */
    std::optional<ui::PointedRow> ListPageView::drawGive()
    {
        const bool items = _facts->kind == ListKind::Items;
        const std::string action = items ? ROLL_LIST : SPAWN_LIST;
        const auto stops = items ? std::span<const int>(ROLL_STOPS) : std::span<const int>(SPAWN_LIST_STOPS);
        const auto label = common::text("action." + action);
        const ui::RowFavorite favorite{ .action = action,
            .params = { { "list", actions::FormRef{ .plugin = _facts->plugin, .localId = _facts->localId } },
                { actions::COUNT_PARAM, stops[(std::min)(_stop, stops.size() - 1)] } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = GIVE_KEY,
                .label = label,
                .stops = stops,
                .buttonText =
                    [&action](const int amount) {
                        return common::formatText("action." + action + ".button", amount);
                    },
                .favorite = &favorite },
            _stop,
            _results,
            [&action](const ui::ActionRowDrawn&) {
                return common::text("action." + action + ".help");
            });
        if (drawn.pressed) {
            auto params = favorite.params;
            params[actions::COUNT_PARAM] = *drawn.pressed;
            _host.run(action, params, [self = shared_from_this()](const actions::ActionResult& result) {
                self->_results.set(GIVE_KEY, result);
            });
        }
        if (!items) {
            if (auto where = areas::pointing::drawWhere(ImGui::GetCursorScreenPos())) {
                return where;
            }
        }
        return drawn.pointed;
    }

    /**
     * The lists in this one, each a row with its editor ID, its level and count muted beside Open, which opens its page.
     * Nothing where it holds none.
     */
    std::optional<ui::PointedRow> ListPageView::drawLists(const float width)
    {
        const auto count = static_cast<std::size_t>(std::ranges::count_if(_facts->entries, &LeveledEntry::isList));
        if (count == 0) {
            return std::nullopt;
        }
        const auto title = common::text("listPage.lists");
        std::optional<ui::PointedRow> pointed;
        if (ui::drawFoldingHeading(title, "lists", _listsFolded, std::to_string(count), width)) {
            pointed = ui::PointedRow{ .text = title, .help = common::text(_listsFolded ? "listPage.section.helpFolded" : "listPage.section.help") };
        }
        const auto tag = common::text("listPage.tag.script");
        for (std::size_t place = 0; !_listsFolded && place < _facts->entries.size(); ++place) {
            const auto& entry = _facts->entries[place];
            if (!entry.isList) {
                continue;
            }
            // a list may hold another at several levels, so its place tells its rows apart
            const auto key = std::format("list:{}", place);
            const auto detail =
                dotted({ common::formatText("listPage.entry.level", entry.level), entry.count == 1 ? std::string() : std::format("\xC3\x97{}", entry.count), chanceText(entry) });
            std::size_t stop = 0;
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = entry.name,
                    .buttonText =
                        [](int) {
                            return common::text("lists.open");
                        },
                    .tag = entry.byScript ? std::string_view(tag) : std::string_view(),
                    .wholeRow = false,
                    .detail = detail },
                stop);
            if (drawn.pressed) {
                _host.open(entry.formId);
            }
            if (drawn.hovered) {
                pointed = ui::PointedRow{ .text = entry.name, .help = entryHelp(entry) };
            }
        }
        return pointed;
    }

    /**
     * The items or the NPCs in the list, each a read-only line: its level, then how many of what, its chance of nothing
     * and a script's mark muted after it. Nothing where it holds lists only.
     */
    std::optional<ui::PointedRow> ListPageView::drawThings(const float width)
    {
        const auto count = static_cast<std::size_t>(std::ranges::count_if(_facts->entries, std::not_fn(&LeveledEntry::isList)));
        if (count == 0) {
            return std::nullopt;
        }
        const auto title = common::text(_facts->kind == ListKind::Items ? "lists.kind.items" : "lists.kind.npcs");
        std::optional<ui::PointedRow> pointed;
        if (ui::drawFoldingHeading(title, "things", _thingsFolded, std::to_string(count), width)) {
            pointed = ui::PointedRow{ .text = title, .help = common::text(_thingsFolded ? "listPage.section.helpFolded" : "listPage.section.help") };
        }
        if (_thingsFolded) {
            return pointed;
        }
        const auto byScript = common::text("listPage.entry.byScript");
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        for (std::size_t place = 0; place < _facts->entries.size(); ++place) {
            const auto& entry = _facts->entries[place];
            if (entry.isList) {
                continue;
            }
            const auto name = entry.name.empty() ? common::text("listPage.entry.missing") : entry.name;
            const auto value = entry.count == 1 ? name : std::format("{} \xC3\x97 {}", entry.count, name);
            const auto pos = ImGui::GetCursorScreenPos();
            const bool hovered =
                ui::drawPropLine(common::formatText("listPage.entry.level", entry.level), value, width, dotted({ chanceText(entry), entry.byScript ? byScript : std::string() }));
            controls::targets().add(controls::target::ROW, std::format("entry:{}", place), ImRect(pos, ImVec2(pos.x + width, ImGui::GetItemRectMax().y)));
            if (hovered) {
                pointed = ui::PointedRow{ .text = name, .help = entryHelp(entry) };
            }
        }
        ImGui::PopStyleVar();
        return pointed;
    }
}

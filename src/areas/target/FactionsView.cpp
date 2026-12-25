#include "FactionsView.h"

#include <algorithm>
#include <array>
#include <format>

#include <imgui.h>

#include "FactionActions.h"
#include "areas/player/ReputationActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/perf/Perf.h"
#include "ui/EditRow.h"
#include "ui/Rows.h"

using cheats_tools::player::Relation;
using cheats_tools::player::RELATION_COUNT;
using cheats_tools::player::RELATION_IDS;
using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;

namespace
{
    namespace controls = f4cf::imgui::controls;

    constexpr auto FROM_KEY = "factions.from";
    constexpr auto SHOW_KEY = "factions.show";
    constexpr auto SET_KEY = "factions.set";

    // how long a row shows the relation it set while the game's read is the one before
    constexpr double SET_RELATION_SECONDS = 1.0;

    std::string relationText(const Relation relation)
    {
        return common::text(std::string("reputation.relation.") + RELATION_IDS[static_cast<std::size_t>(relation)]);
    }
}

namespace cheats_tools::areas::target
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * factions, taken again as another actor is picked.
     */
    std::optional<ui::PointedRow> FactionsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        if (const auto actor = _host.actor(); actor != _actor) {
            _actor = actor;
            _browser.markStale();
        }
        return _browser.draw(width,
            height,
            { .id = "FactionRows",
                .index = index,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(std::nullopt, _browser.query()).size();
                    },
                .lead =
                    [&] {
                        return lead();
                    },
                .drawRow =
                    [&](std::size_t, const std::size_t row, float) {
                        return drawFaction(*index, _listed[row]);
                    },
                .nothingHere = !_all && _actor == 0 ? "factions.nobodyPicked" : "" });
    }

    /**
     * Keeps the panel's query, so the page shows only the factions it finds, and answers how many of the load order match
     * it, which the area list counts.
     */
    std::size_t FactionsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("FactionsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in the load order, as the area list counted it.
     */
    void FactionsView::shown(const bool searching)
    {
        if (searching) {
            _plugin.reset();
            _all = true;
        }
        _browser.markStale();
    }

    void FactionsView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void FactionsView::setShowAll(const bool all)
    {
        _all = all;
        _browser.markStale();
    }

    void FactionsView::setRelations(const bool relations)
    {
        _relations = relations;
        _browser.markStale();
    }

    /**
     * The places of a plugin's factions that the query finds, the picked actor's alone unless every one is asked for.
     */
    std::vector<std::size_t> FactionsView::find(const RecordIndex& index, const std::optional<std::size_t> plugin, const bool all) const
    {
        auto places = index.find(plugin, _browser.query());
        if (!all) {
            std::erase_if(places, [&](const std::size_t place) {
                return _host.rank(index.records()[place]).value_or(-1) < 0;
            });
        }
        return places;
    }

    /**
     * Takes the page's factions again, and the options of From and Show with their counts: each plugin with any to list,
     * the one chosen always.
     */
    void FactionsView::refresh(const RecordIndex& index)
    {
        const auto everywhere = find(index, std::nullopt, _all);
        std::vector<std::size_t> counts(index.plugins().size());
        for (const auto place : everywhere) {
            ++counts[index.records()[place].plugin];
        }
        _sourceOptions.assign(1, std::nullopt);
        _sourceNames.assign(1, common::text("factions.source.all"));
        _sourceCounts.assign(1, std::to_string(everywhere.size()));
        for (const auto plugin : index.sources()) {
            if (counts[plugin] > 0 || plugin == _plugin) {
                _sourceOptions.emplace_back(plugin);
                _sourceNames.push_back(index.plugins()[plugin]);
                _sourceCounts.push_back(std::to_string(counts[plugin]));
            }
        }
        _showNames = { common::text("factions.show.its"), common::text("factions.show.all") };
        _showCounts = { std::to_string(find(index, _plugin, false).size()), std::to_string(find(index, _plugin, true).size()) };
        _setNames = { common::text("factions.set.member"), common::text("factions.set.relation") };
        _listed = _plugin ? find(index, _plugin, _all) : everywhere;
        _browser.list().setSections({ { .id = "factions", .name = {}, .count = _listed.size(), .rows = _listed.size() } }, ui::Headings::None);
    }

    /**
     * What stands above the factions: the heading, what the filters choose ("All plugins · Its factions"), then From, Show
     * and Set.
     */
    ui::FilterLead FactionsView::lead()
    {
        const auto found = std::ranges::find(_sourceOptions, _plugin);
        const auto source = found == _sourceOptions.end() ? std::size_t{ 0 } : static_cast<std::size_t>(found - _sourceOptions.begin());
        const std::size_t show = _all ? 1 : 0;
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sourceNames[source], _showNames[show]), .listed = _listed.size() };
        lead.choices.push_back({ .key = FROM_KEY,
            .names = { _sourceNames.begin(), _sourceNames.end() },
            .chosen = source,
            .counts = { _sourceCounts.begin(), _sourceCounts.end() },
            .ruleAfter = 0,
            .help = common::text("factions.from.help"),
            .pick = [this](const std::size_t option) {
                setSource(_sourceOptions[option]);
            } });
        lead.choices.push_back({ .key = SHOW_KEY,
            .names = { _showNames.begin(), _showNames.end() },
            .chosen = show,
            .counts = { _showCounts.begin(), _showCounts.end() },
            .help = common::text("factions.show.help"),
            .pick = [this](const std::size_t option) {
                setShowAll(option == 1);
            } });
        lead.choices.push_back({ .key = SET_KEY,
            .names = { _setNames.begin(), _setNames.end() },
            .chosen = _relations ? std::size_t{ 1 } : std::size_t{ 0 },
            .help = common::text("factions.set.help"),
            .pick = [this](const std::size_t option) {
                setRelations(option == 1);
            } });
        return lead;
    }

    /**
     * A faction's row: its editor ID, what of it the search found, and what Set chooses. The help line has the faction's
     * name, its form ID and plugin, the actor's place in it and how it treats the player.
     */
    std::optional<ui::PointedRow> FactionsView::drawFaction(const RecordIndex& index, const std::size_t place)
    {
        const auto& listed = index.records()[place];
        const auto& plugin = index.plugins()[listed.plugin];
        const auto key = std::format("{}:0x{:X}", plugin, listed.localId);
        const actions::FormRef form{ .plugin = plugin, .localId = listed.localId };
        const bool hovered = _relations ? drawRelation(listed, key, form) : drawMember(listed, key, form);
        _results.follow(key, hovered);
        if (!hovered) {
            return std::nullopt;
        }
        auto help = common::formatText("factions.row.help", std::format("{:08X}", listed.formId), plugin);
        if (!listed.name.empty()) {
            help = listed.name + ". " + help;
        }
        if (const auto rank = _host.rank(listed)) {
            const auto name = _host.actorName();
            help += " " + (*rank < 0 ? common::formatText("factions.row.notMember", name) : common::formatText("factions.row.member", name, *rank));
        } else if (!_relations) {
            help += " " + _host.whyNoActor();
        }
        if (const auto relation = _host.relation(listed)) {
            help += " " + common::formatText("factions.row.relation", relationText(*relation));
        }
        ui::PointedRow pointed{ .text = listed.editorId, .help = std::move(help) };
        _results.tell(key, pointed);
        return pointed;
    }

    /**
     * The switch of whether the picked actor is in the faction, off and disabled with no actor picked. Whether the ray is on
     * the row.
     */
    bool FactionsView::drawMember(const ListedRecord& listed, const std::string& key, const actions::FormRef& form)
    {
        const auto rank = _host.rank(listed);
        const auto found = ui::foundInIdentifier(_browser.query(), listed.editorId);
        bool in = rank.value_or(-1) >= 0;
        if (controls::labelledSwitcher(listed.editorId, in, { .mark = _results.mark(key), .disabled = !rank, .found = found, .slot = ui::slotWidth(), .key = key }) && rank) {
            _host.run(SET_MEMBER, { { "faction", form }, { actions::VALUE_PARAM, in ? 1 : 0 } }, ui::keepRefusal(_results, key));
        }
        return ImGui::IsItemHovered();
    }

    /**
     * The stepper of how the faction treats the player, the relation just set shown until the game's read agrees, up to
     * SET_RELATION_SECONDS. Whether the ray is on the row.
     */
    bool FactionsView::drawRelation(const ListedRecord& listed, const std::string& key, const actions::FormRef& form)
    {
        auto relation = _host.relation(listed);
        if (_set && _set->faction == listed.formId && relation) {
            if (*relation != _set->relation && ImGui::GetTime() - _set->time < SET_RELATION_SECONDS) {
                relation = _set->relation;
            } else {
                _set.reset();
            }
        }
        std::array<std::string, RELATION_COUNT> texts;
        std::array<std::string_view, RELATION_COUNT> options;
        for (std::size_t option = 0; option < RELATION_COUNT; ++option) {
            texts[option] = relationText(static_cast<Relation>(option));
            options[option] = texts[option];
        }
        const auto found = ui::foundInIdentifier(_browser.query(), listed.editorId);
        auto chosen = static_cast<std::size_t>(relation.value_or(Relation::Neutral));
        if (controls::labelledStepper(listed.editorId,
                chosen,
                options,
                { .mark = _results.mark(key), .disabled = !relation, .found = found, .slot = ui::slotWidth(), .key = key }) &&
            relation && chosen < RELATION_COUNT) {
            _set = SetRelation{ .faction = listed.formId, .relation = static_cast<Relation>(chosen), .time = ImGui::GetTime() };
            _host.run(player::SET_RELATION, { { "faction", form }, { "relation", static_cast<int>(chosen) } }, ui::keepRefusal(_results, key));
        }
        return ImGui::IsItemHovered();
    }
}

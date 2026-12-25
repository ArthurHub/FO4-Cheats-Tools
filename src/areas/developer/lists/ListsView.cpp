#include "ListsView.h"

#include <algorithm>
#include <format>

#include <imgui.h>

#include "core/common/Texts.h"
#include "core/perf/Perf.h"
#include "ui/ActionRows.h"

using cheats_tools::lists::LeveledIndex;
using cheats_tools::lists::LIST_KIND_IDS;
using cheats_tools::lists::ListKind;

namespace
{
    constexpr auto FROM_KEY = "lists.from";
    constexpr auto TYPE_KEY = "lists.type";

    /**
     * A kind's name in the Type list and as its section's heading, every kind's for none.
     */
    std::string kindName(const std::optional<ListKind> kind)
    {
        return common::text(kind ? "lists.kind." + std::string(LIST_KIND_IDS[static_cast<std::size_t>(*kind)]) : "lists.kind.all");
    }
}

namespace cheats_tools::areas::developer::lists
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the lists.
     */
    std::optional<ui::PointedRow> ListsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = "LeveledListRows",
                .index = index,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(std::nullopt, std::nullopt, _browser.query()).size();
                    },
                .lead =
                    [&] {
                        return lead();
                    },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawList(*index, _sections[section].second[row]);
                    } });
    }

    /**
     * Keeps the panel's query, so the page shows only the lists it finds, and answers how many of every plugin and kind
     * match it, which the area list counts.
     */
    std::size_t ListsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("ListsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every plugin and kind, as the area list
     * counted it.
     */
    void ListsView::shown(const bool searching)
    {
        if (searching) {
            _plugin.reset();
            _kind.reset();
        }
        _browser.markStale();
    }

    void ListsView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void ListsView::setKind(const std::optional<ListKind> kind)
    {
        _kind = kind;
        _browser.markStale();
    }

    /**
     * Takes the page's lists again, in a section for each kind that has any, and the options of From and Type with their
     * counts: each plugin with lists of the kind, the one chosen always, and every kind.
     */
    void ListsView::refresh(const LeveledIndex& index)
    {
        _sources = ui::pluginOptions(common::text("lists.source.all"), index, _plugin, [&](const std::optional<std::size_t> plugin) {
            return index.count(plugin, _kind);
        });
        _kinds.clear();
        _kinds.add(std::nullopt, kindName(std::nullopt), index.count(_plugin, std::nullopt));
        _kinds.addRule();
        for (const auto kind : { ListKind::Items, ListKind::Npcs }) {
            _kinds.add(kind, kindName(kind), index.count(_plugin, kind));
        }

        _sections.clear();
        _listed = 0;
        std::vector<ui::ListSection> sections;
        for (const auto kind : { ListKind::Items, ListKind::Npcs }) {
            auto places = _kind && *_kind != kind ? std::vector<std::size_t>() : index.find(_plugin, kind, _browser.query());
            if (places.empty()) {
                continue;
            }
            const auto id = std::string(LIST_KIND_IDS[static_cast<std::size_t>(kind)]);
            _listed += places.size();
            sections.push_back({ .id = id, .name = kindName(kind), .count = places.size(), .rows = places.size() });
            _sections.emplace_back(id, std::move(places));
        }
        const auto headings = _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain;
        _browser.list().setSections(std::move(sections), headings);
    }

    /**
     * What stands above the lists: the heading, what the filters choose ("Fallout4.esm · Items"), then From and Type,
     * each its options with their counts, a rule after All plugins.
     */
    ui::FilterLead ListsView::lead()
    {
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sources.nameOf(_plugin), _kind ? _kinds.nameOf(_kind) : common::text("lists.heading.allKinds")),
            .listed = _listed };
        lead.choices.push_back(_sources.choice(FROM_KEY, _plugin, common::text("lists.from.help"), [this](const auto chosen) {
            setSource(chosen);
        }));
        lead.choices.push_back(_kinds.choice(TYPE_KEY, _kind, common::text("lists.type.help"), [this](const auto chosen) {
            setKind(chosen);
        }));
        return lead;
    }

    /**
     * A list's row: its editor ID, what of it the search found, and Open, which opens its page a level down, pressed on
     * the button only. No star: opening a page is not an action. The help line has what it gives and its plugin.
     */
    std::optional<ui::PointedRow> ListsView::drawList(const LeveledIndex& index, const std::size_t place)
    {
        const auto& list = index.lists()[place];
        const auto& plugin = index.plugins()[list.plugin];
        const auto key = std::format("{}:0x{:X}", plugin, list.localId);
        const auto found = ui::foundInIdentifier(_browser.query(), list.editorId);
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = list.editorId,
                .buttonText =
                    [](int) {
                        return common::text("lists.open");
                    },
                .found = found,
                .wholeRow = false },
            stop);
        if (drawn.pressed) {
            _host.open(list.formId);
        }
        if (!drawn.hovered) {
            return std::nullopt;
        }
        const auto help = list.kind == ListKind::Items ? "lists.row.items.help" : "lists.row.npcs.help";
        return ui::PointedRow{ .text = list.editorId, .help = common::formatText(help, std::format("{:08X}", list.formId), plugin) };
    }
}

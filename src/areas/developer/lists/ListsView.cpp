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

    /**
     * An option's place in a choice, the first where it is not listed.
     */
    template <typename T>
    std::size_t placeOf(const std::vector<T>& options, const T& option)
    {
        const auto found = std::ranges::find(options, option);
        return found == options.end() ? 0 : static_cast<std::size_t>(found - options.begin());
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
        _sourceOptions.assign(1, std::nullopt);
        _sourceNames.assign(1, common::text("lists.source.all"));
        _sourceCounts.assign(1, std::to_string(index.count(std::nullopt, _kind)));
        for (const auto plugin : index.sources()) {
            const auto count = index.count(plugin, _kind);
            if (count > 0 || plugin == _plugin) {
                _sourceOptions.emplace_back(plugin);
                _sourceNames.push_back(index.plugins()[plugin]);
                _sourceCounts.push_back(std::to_string(count));
            }
        }
        _kindOptions.clear();
        _kindNames.clear();
        _kindCounts.clear();
        for (const auto kind : { std::optional<ListKind>(), std::optional(ListKind::Items), std::optional(ListKind::Npcs) }) {
            _kindOptions.push_back(kind);
            _kindNames.push_back(kindName(kind));
            _kindCounts.push_back(std::to_string(index.count(_plugin, kind)));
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
        const auto source = placeOf(_sourceOptions, _plugin);
        const auto kind = placeOf(_kindOptions, _kind);
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sourceNames[source], _kind ? _kindNames[kind] : common::text("lists.heading.allKinds")), .listed = _listed };
        lead.choices.push_back({ .key = FROM_KEY,
            .names = { _sourceNames.begin(), _sourceNames.end() },
            .chosen = source,
            .counts = { _sourceCounts.begin(), _sourceCounts.end() },
            .ruleAfter = 0,
            .help = common::text("lists.from.help"),
            .pick = [this](const std::size_t option) {
                setSource(_sourceOptions[option]);
            } });
        lead.choices.push_back({ .key = TYPE_KEY,
            .names = { _kindNames.begin(), _kindNames.end() },
            .chosen = kind,
            .counts = { _kindCounts.begin(), _kindCounts.end() },
            .ruleAfter = 0,
            .help = common::text("lists.type.help"),
            .pick = [this](const std::size_t option) {
                setKind(_kindOptions[option]);
            } });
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
        std::vector<ui::controls::TextRange> found;
        for (const auto& range : search::matchIdentifierRanges(_browser.query(), list.editorId)) {
            found.push_back({ .begin = range.begin, .end = range.end });
        }
        if (found.empty()) {
            found = ui::foundIn(_browser.query(), list.editorId);
        }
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

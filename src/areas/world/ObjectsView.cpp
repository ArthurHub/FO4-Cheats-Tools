#include "ObjectsView.h"

#include <algorithm>
#include <format>

#include <imgui.h>

#include "Objects.h"
#include "core/common/Texts.h"
#include "core/perf/Perf.h"

using cheats_tools::world::OBJECT_TYPES;
using cheats_tools::world::ObjectIndex;
using cheats_tools::world::ObjectType;

namespace
{
    constexpr auto FROM_KEY = "objects.from";
    constexpr auto TYPE_KEY = "objects.type";

    /**
     * A type's name in the Type list and as its section's heading, every type's for none.
     */
    std::string typeName(const std::optional<ObjectType> type)
    {
        return common::text(type ? "objects.type." + std::string(cheats_tools::world::objectTypeId(*type)) : "objects.type.all");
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

namespace cheats_tools::areas::world
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the objects.
     */
    std::optional<ui::PointedRow> ObjectsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        const bool pickPlugin = _type && cheats_tools::world::needsPlugin(_plugin, *_type, _browser.query());
        return _browser.draw(width,
            height,
            { .id = "ObjectRows",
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
                        return drawObject(*index, _sections[section].second[row]);
                    },
                .nothingHere = pickPlugin ? "objects.pickPlugin" : "" });
    }

    /**
     * Keeps the panel's query, so the page shows only the objects it finds, and answers how many of every plugin and type
     * match it, which the area list counts.
     */
    std::size_t ObjectsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("ObjectsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every plugin and type, as the area list
     * counted it.
     */
    void ObjectsView::shown(const bool searching)
    {
        if (searching) {
            _plugin.reset();
            _type.reset();
        }
        _browser.markStale();
    }

    void ObjectsView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void ObjectsView::setType(const std::optional<ObjectType> type)
    {
        _type = type;
        _browser.markStale();
    }

    /**
     * Takes the page's objects again, in a section for each type that has any to list, and the options of From and Type
     * with their counts: each plugin with objects of the type, the one chosen always, and every type.
     */
    void ObjectsView::refresh(const ObjectIndex& index)
    {
        _sourceOptions.assign(1, std::nullopt);
        _sourceNames.assign(1, common::text("objects.source.all"));
        _sourceCounts.assign(1, std::to_string(index.count(std::nullopt, _type)));
        for (const auto plugin : index.sources()) {
            const auto count = index.count(plugin, _type);
            if (count > 0 || plugin == _plugin) {
                _sourceOptions.emplace_back(plugin);
                _sourceNames.push_back(index.plugins()[plugin]);
                _sourceCounts.push_back(std::to_string(count));
            }
        }
        _typeOptions.assign(1, std::nullopt);
        _typeOptions.insert(_typeOptions.end(), OBJECT_TYPES.begin(), OBJECT_TYPES.end());
        _typeNames.clear();
        _typeCounts.clear();
        for (const auto type : _typeOptions) {
            _typeNames.push_back(typeName(type));
            _typeCounts.push_back(std::to_string(index.count(_plugin, type)));
        }

        _sections.clear();
        _listed = 0;
        std::vector<ui::ListSection> sections;
        for (const auto type : OBJECT_TYPES) {
            if ((_type && *_type != type) || cheats_tools::world::needsPlugin(_plugin, type, _browser.query())) {
                continue;
            }
            auto places = index.find(_plugin, type, _browser.query());
            if (places.empty()) {
                continue;
            }
            const auto id = std::string(cheats_tools::world::objectTypeId(type));
            _listed += places.size();
            sections.push_back({ .id = id, .name = typeName(type), .count = places.size(), .rows = places.size() });
            _sections.emplace_back(id, std::move(places));
        }
        const auto headings = _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain;
        _browser.list().setSections(std::move(sections), headings);
    }

    /**
     * What stands above the objects: the heading, what the filters choose ("Fallout4.esm · Furniture"), then From and
     * Type, each its options with their counts, a rule after the first, which stands for all.
     */
    ui::FilterLead ObjectsView::lead()
    {
        const auto source = placeOf(_sourceOptions, _plugin);
        const auto type = placeOf(_typeOptions, _type);
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sourceNames[source], _type ? _typeNames[type] : common::text("objects.heading.allTypes")),
            .listed = _listed };
        lead.choices.push_back({ .key = FROM_KEY,
            .names = { _sourceNames.begin(), _sourceNames.end() },
            .chosen = source,
            .counts = { _sourceCounts.begin(), _sourceCounts.end() },
            .ruleAfter = 0,
            .help = common::text("objects.from.help"),
            .pick = [this](const std::size_t option) {
                setSource(_sourceOptions[option]);
            } });
        lead.choices.push_back({ .key = TYPE_KEY,
            .names = { _typeNames.begin(), _typeNames.end() },
            .chosen = type,
            .counts = { _typeCounts.begin(), _typeCounts.end() },
            .ruleAfter = 0,
            .help = common::text("objects.type.help"),
            .pick = [this](const std::size_t option) {
                setType(_typeOptions[option]);
            } });
        return lead;
    }

    /**
     * An object's row: its editor ID, what of it the search found, Place, pressed on the button only, as a press starts to
     * point, and the star. The help line has the name the player sees, where it has one, its form ID and its plugin.
     */
    std::optional<ui::PointedRow> ObjectsView::drawObject(const ObjectIndex& index, const std::size_t place)
    {
        const auto& object = index.objects()[place];
        const auto& plugin = index.plugins()[object.plugin];
        const auto key = std::format("{}:0x{:X}", plugin, object.localId);
        const auto found = ui::foundInIdentifier(_browser.query(), object.editorId);
        const ui::RowFavorite favorite{ .action = PLACE_OBJECT, .params = { { OBJECT_PARAM, actions::FormRef{ .plugin = plugin, .localId = object.localId } } } };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = object.editorId,
                .buttonText =
                    [](int) {
                        return common::text("action.world.placeObject.button");
                    },
                .found = found,
                .favorite = &favorite,
                .wholeRow = false,
                .detail = object.name },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                const auto formId = std::format("{:08X}", object.formId);
                return object.name.empty() ? common::formatText("objects.row.help", formId, plugin) : common::formatText("objects.row.named.help", object.name, formId, plugin);
            });
        if (drawn.pressed && _host.run) {
            _host.run(PLACE_OBJECT, favorite.params, _results.keeper(key));
        }
        return drawn.pointed;
    }
}

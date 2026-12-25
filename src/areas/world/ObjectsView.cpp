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
        _sources = ui::pluginOptions(common::text("objects.source.all"), index, _plugin, [&](const std::optional<std::size_t> plugin) {
            return index.count(plugin, _type);
        });
        _types.clear();
        _types.add(std::nullopt, typeName(std::nullopt), index.count(_plugin, std::nullopt));
        _types.addRule();
        for (const auto type : OBJECT_TYPES) {
            _types.add(type, typeName(type), index.count(_plugin, type));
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
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sources.nameOf(_plugin), _type ? _types.nameOf(_type) : common::text("objects.heading.allTypes")),
            .listed = _listed };
        lead.choices.push_back(_sources.choice(FROM_KEY, _plugin, common::text("objects.from.help"), [this](const auto chosen) {
            setSource(chosen);
        }));
        lead.choices.push_back(_types.choice(TYPE_KEY, _type, common::text("objects.type.help"), [this](const auto chosen) {
            setType(chosen);
        }));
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

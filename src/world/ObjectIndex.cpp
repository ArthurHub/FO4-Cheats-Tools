#include "ObjectIndex.h"

#include <algorithm>
#include <utility>

namespace cheats_tools::world
{
    /**
     * The objects by editor ID, case ignored as the search folds it, those of one editor ID in load order.
     */
    ObjectIndex::ObjectIndex(std::vector<std::string> plugins, std::vector<WorldObject> objects)
        : _plugins(std::move(plugins)),
          _objects(std::move(objects)),
          _counts(_plugins.size())
    {
        std::erase_if(_objects, [&](const WorldObject& object) {
            return object.plugin >= _plugins.size();
        });
        search::sortByIdentifier(_objects, &WorldObject::editorId, &WorldObject::formId);
        for (const auto& object : _objects) {
            _editorIds.push_back(search::foldedIdentifier(object.editorId));
            _names.emplace_back(object.name);
            ++_counts[object.plugin][static_cast<std::size_t>(object.type)];
        }
        for (std::size_t plugin = 0; plugin < _plugins.size(); ++plugin) {
            if (std::ranges::any_of(_counts[plugin], [](const std::size_t count) {
                    return count > 0;
                })) {
                _sources.push_back(plugin);
            }
        }
    }

    /**
     * The places of the objects of a plugin and a type, any with none, that a query finds: every word of it starting a word
     * of the editor ID or of the name, or the editor ID itself, or the whole of it the form ID or the form ID within the
     * plugin.
     */
    std::vector<std::size_t> ObjectIndex::find(const std::optional<std::size_t> plugin, const std::optional<ObjectType> type, const search::SearchQuery& query) const
    {
        const auto formId = search::formIdQuery(query.text());
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < _objects.size(); ++place) {
            const auto& object = _objects[place];
            if ((plugin && object.plugin != *plugin) || (type && object.type != *type)) {
                continue;
            }
            if (query.empty() || search::matches(query, _editorIds[place]) || (!object.name.empty() && search::matches(query, _names[place])) ||
                (formId && (*formId == object.formId || *formId == object.localId))) {
                found.push_back(place);
            }
        }
        return found;
    }

    /**
     * How many objects a plugin has of a type, any with none.
     */
    std::size_t ObjectIndex::count(const std::optional<std::size_t> plugin, const std::optional<ObjectType> type) const
    {
        std::size_t total = 0;
        for (std::size_t place = plugin.value_or(0); place < (plugin ? *plugin + 1 : _counts.size()); ++place) {
            for (const auto each : OBJECT_TYPES) {
                total += !type || *type == each ? _counts[place][static_cast<std::size_t>(each)] : 0;
            }
        }
        return total;
    }

    /**
     * The object of a form ID in this game, null for a form that is none.
     */
    const WorldObject* ObjectIndex::byForm(const std::uint32_t formId) const
    {
        const auto found = std::ranges::find(_objects, formId, &WorldObject::formId);
        return found == _objects.end() ? nullptr : &*found;
    }

    /**
     * A type's id, as devbench names it and its text's key ends.
     */
    std::string_view objectTypeId(const ObjectType type)
    {
        switch (type) {
        case ObjectType::Furniture:
            return "furniture";
        case ObjectType::Containers:
            return "containers";
        case ObjectType::Activators:
            return "activators";
        case ObjectType::Doors:
            return "doors";
        case ObjectType::Lights:
            return "lights";
        case ObjectType::Flora:
            return "flora";
        case ObjectType::MovableStatics:
            return "movableStatics";
        case ObjectType::Statics:
            break;
        }
        return "statics";
    }

    /**
     * The type of a record's four-letter type, none for a record that is no world object, as an item or an NPC.
     */
    std::optional<ObjectType> objectTypeOf(const std::string_view recordType)
    {
        constexpr std::array<std::pair<std::string_view, ObjectType>, 12> TYPES{ { { "FURN", ObjectType::Furniture },
            { "CONT", ObjectType::Containers },
            { "ACTI", ObjectType::Activators },
            { "TACT", ObjectType::Activators },
            { "TERM", ObjectType::Activators },
            { "DOOR", ObjectType::Doors },
            { "LIGH", ObjectType::Lights },
            { "FLOR", ObjectType::Flora },
            { "TREE", ObjectType::Flora },
            { "MSTT", ObjectType::MovableStatics },
            { "STAT", ObjectType::Statics },
            { "SCOL", ObjectType::Statics } } };
        const auto found = std::ranges::find(TYPES, recordType, &std::pair<std::string_view, ObjectType>::first);
        return found == TYPES.end() ? std::nullopt : std::optional(found->second);
    }

    /**
     * Whether a type's objects are listed only once a plugin is chosen or something is searched for: the statics, of which
     * a load order has tens of thousands.
     */
    bool needsPlugin(const std::optional<std::size_t> plugin, const ObjectType type, const search::SearchQuery& query)
    {
        return type == ObjectType::Statics && !plugin && query.empty();
    }
}
